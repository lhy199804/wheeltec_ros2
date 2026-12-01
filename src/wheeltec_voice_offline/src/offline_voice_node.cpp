#include "wheeltec_voice_offline/offline_voice_node.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <thread>
#include <utility>

#include <ament_index_cpp/get_package_share_directory.hpp>

#include "wheeltec_voice_offline/audio_util.hpp"
#include "wheeltec_voice_offline/utterance_filter.hpp"

namespace wheeltec_voice_offline {
namespace {

void RequireFile(const std::string & path, const char * what) {
  if (!std::filesystem::is_regular_file(path)) {
    throw std::runtime_error(std::string("missing ") + what + ": " + path);
  }
}

std::string ReadTrimmedFile(const std::string & path) {
  std::ifstream in(path);
  if (!in) {
    return {};
  }
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  const auto is_space = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
  while (!text.empty() && is_space(text.back())) {
    text.pop_back();
  }
  const auto first = std::find_if_not(text.begin(), text.end(), is_space);
  text.erase(text.begin(), first);
  return text;
}

}  // namespace

OfflineVoiceNode::OfflineVoiceNode() : rclcpp::Node("offline_voice_node") {
  LoadParameters();

  asr_ = std::make_unique<AsrEngine>(asr_options_);
  if (!asr_->ok()) {
    throw std::runtime_error("failed to initialize ASR engine, check asr_model_dir");
  }
  tts_ = std::make_unique<TtsEngine>(tts_options_);
  if (!tts_->ok()) {
    throw std::runtime_error("failed to initialize TTS engine (tts_model_dir=" +
                             tts_options_.model_dir +
                             ", tts_model_type=" + TtsModelTypeName(tts_model_type_resolved_) +
                             ", tts_reference_wav=" + tts_options_.reference_wav + ")");
  }
  playback_ = std::make_unique<AlsaPlayback>(speaker_device_);
  capture_ = std::make_unique<AlsaCapture>(mic_device_);
  greeting_ = std::make_unique<GreetingPlayer>(playback_.get(), tts_.get());

  words_pub_ = create_publisher<std_msgs::msg::String>("/voice_words", 10);
  awake_sub_ = create_subscription<std_msgs::msg::Int8>(
      "/awake_flag", 10, std::bind(&OfflineVoiceNode::AwakeCallback, this, std::placeholders::_1));
  voice_flag_sub_ = create_subscription<std_msgs::msg::Int8>(
      "/voice_flag", 10, std::bind(&OfflineVoiceNode::VoiceFlagCallback, this, std::placeholders::_1));
  feedback_sub_ = create_subscription<std_msgs::msg::String>(
      "/feedback_words", 10, std::bind(&OfflineVoiceNode::FeedbackCallback, this, std::placeholders::_1));

  capture_thread_ = std::thread(&OfflineVoiceNode::CaptureLoop, this);
  speech_thread_ = std::thread(&OfflineVoiceNode::SpeechLoop, this);

  RCLCPP_INFO(get_logger(), "offline voice ready: mic=%s speaker=%s", mic_device_.c_str(),
              speaker_device_.c_str());
}

OfflineVoiceNode::~OfflineVoiceNode() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    shutdown_ = true;
    speech_queue_.clear();
  }
  cv_.notify_all();
  if (playback_) {
    playback_->Abort();
  }
  if (capture_) {
    capture_->Abort();
  }
  if (capture_thread_.joinable()) {
    capture_thread_.join();
  }
  if (speech_thread_.joinable()) {
    speech_thread_.join();
  }
}

void OfflineVoiceNode::LoadParameters() {
  mic_device_ = declare_parameter<std::string>("mic_device", "hw:CARD=XFMDPV0018,DEV=0");
  speaker_device_ = declare_parameter<std::string>("speaker_device", "plughw:CARD=Device,DEV=0");

  asr_options_.model_dir = declare_parameter<std::string>("asr_model_dir", "");
  asr_options_.tokens = declare_parameter<std::string>("asr_tokens", "");
  asr_options_.num_threads = declare_parameter<int>("asr_num_threads", 2);
  asr_options_.rules.rule1_min_trailing_silence =
      static_cast<float>(declare_parameter<double>("rule1_min_trailing_silence", 0.8));
  asr_options_.rules.rule2_min_trailing_silence =
      static_cast<float>(declare_parameter<double>("rule2_min_trailing_silence", 1.6));
  asr_options_.rules.rule3_min_utterance_length =
      static_cast<float>(declare_parameter<double>("rule3_min_utterance_length", 20.0));

  tts_options_.model_dir = declare_parameter<std::string>("tts_model_dir", "");
  tts_options_.model = declare_parameter<std::string>("tts_model", "");
  tts_options_.tokens = declare_parameter<std::string>("tts_tokens", "");
  tts_options_.lexicon = declare_parameter<std::string>("tts_lexicon", "");
  tts_options_.dict_dir = declare_parameter<std::string>("tts_dict_dir", "");
  tts_options_.noise_scale =
      static_cast<float>(declare_parameter<double>("tts_noise_scale", 0.667));
  tts_options_.noise_scale_w =
      static_cast<float>(declare_parameter<double>("tts_noise_scale_w", 0.8));
  tts_options_.speed = static_cast<float>(declare_parameter<double>("tts_speed", 1.0));
  tts_options_.num_threads = declare_parameter<int>("tts_num_threads", 4);
  tts_options_.speaker_id = declare_parameter<int>("tts_speaker_id", 1);
  tts_options_.encoder = declare_parameter<std::string>("tts_encoder", "");
  tts_options_.decoder = declare_parameter<std::string>("tts_decoder", "");
  tts_options_.vocoder = declare_parameter<std::string>("tts_vocoder", "");
  tts_options_.reference_wav = declare_parameter<std::string>("tts_reference_wav", "");
  tts_options_.reference_text = declare_parameter<std::string>("tts_reference_text", "");
  tts_options_.num_steps = declare_parameter<int>("tts_num_steps", 4);
  tts_options_.guidance_scale =
      static_cast<float>(declare_parameter<double>("tts_guidance_scale", 2.0));
  tts_options_.target_rms =
      static_cast<float>(declare_parameter<double>("tts_target_rms", 0.2));
  tts_options_.feat_scale =
      static_cast<float>(declare_parameter<double>("tts_feat_scale", 0.1));
  tts_options_.t_shift = static_cast<float>(declare_parameter<double>("tts_t_shift", 0.5));
  tts_options_.debug = declare_parameter<bool>("tts_debug", false);
  const std::string tts_model_type = declare_parameter<std::string>("tts_model_type", "auto");

  greeting_pcm_ = declare_parameter<std::string>("greeting_pcm", "");
  greeting_text_ = declare_parameter<std::string>("greeting_text", "请问有什么指示。");
  greeting_timeout_ms_ = declare_parameter<int>("greeting_timeout_ms", 3000);
  tts_timeout_ms_ = declare_parameter<int>("tts_timeout_ms", 30000);
  const int chunk_ms = declare_parameter<int>("capture_chunk_ms", 100);
  wake_words_ = declare_parameter<std::vector<std::string>>(
      "wake_words", {"小微小微", "小薇小薇", "小V小V", "小v小v", "你好小微", "你好小薇", "小星小星"});

  if (asr_options_.model_dir.empty()) {
    throw std::runtime_error("parameter asr_model_dir is required");
  }
  if (!std::filesystem::is_directory(asr_options_.model_dir)) {
    throw std::runtime_error("asr_model_dir is not a directory: " + asr_options_.model_dir);
  }
  RequireFile(asr_options_.model_dir + "/encoder-epoch-99-avg-1.int8.onnx", "ASR encoder");
  RequireFile(asr_options_.model_dir + "/decoder-epoch-99-avg-1.int8.onnx", "ASR decoder");
  RequireFile(asr_options_.model_dir + "/joiner-epoch-99-avg-1.int8.onnx", "ASR joiner");
  RequireFile(asr_options_.tokens.empty() ? asr_options_.model_dir + "/tokens.txt"
                                          : asr_options_.tokens,
              "ASR tokens");

  if (tts_options_.model_dir.empty()) {
    throw std::runtime_error("parameter tts_model_dir is required");
  }
  if (!std::filesystem::is_directory(tts_options_.model_dir)) {
    throw std::runtime_error("tts_model_dir is not a directory: " + tts_options_.model_dir);
  }
  if (tts_options_.speaker_id < 0) {
    throw std::runtime_error("tts_speaker_id must be non-negative");
  }
  if (tts_model_type == "auto") {
    tts_options_.model_type = TtsModelType::kAuto;
  } else if (tts_model_type == "vits") {
    tts_options_.model_type = TtsModelType::kVits;
  } else if (tts_model_type == "zipvoice") {
    tts_options_.model_type = TtsModelType::kZipVoice;
  } else {
    throw std::runtime_error("tts_model_type must be auto, vits or zipvoice: " +
                             tts_model_type);
  }
  if (tts_options_.num_threads < 1) {
    throw std::runtime_error("tts_num_threads must be at least 1");
  }
  if (tts_options_.num_steps < 1) {
    throw std::runtime_error("tts_num_steps must be at least 1");
  }
  if (!(tts_options_.guidance_scale > 0.0f)) {
    throw std::runtime_error("tts_guidance_scale must be positive");
  }
  if (!(tts_options_.target_rms > 0.0f)) {
    throw std::runtime_error("tts_target_rms must be positive");
  }
  if (!(tts_options_.feat_scale > 0.0f)) {
    throw std::runtime_error("tts_feat_scale must be positive");
  }
  if (!(tts_options_.t_shift > 0.0f)) {
    throw std::runtime_error("tts_t_shift must be positive");
  }

  tts_model_type_resolved_ = tts_options_.model_type == TtsModelType::kAuto
                                 ? DetectTtsModelType(tts_options_.model_dir)
                                 : tts_options_.model_type;
  if (tts_model_type_resolved_ == TtsModelType::kZipVoice) {
    if (tts_options_.reference_wav.empty()) {
      tts_options_.reference_wav =
          ament_index_cpp::get_package_share_directory("wheeltec_voice_offline") +
          "/assets/tts_reference.wav";
    }
    if (tts_options_.reference_text.empty()) {
      tts_options_.reference_text = ReadTrimmedFile(
          std::filesystem::path(tts_options_.reference_wav).replace_extension(".txt").string());
    }
  }
  // TtsEngine resolves the .onnx filename and reports missing files itself.

  if (chunk_ms <= 0 || chunk_ms > 1000) {
    throw std::runtime_error("capture_chunk_ms must be in [1, 1000]");
  }
  if (greeting_timeout_ms_ <= 0) {
    throw std::runtime_error("greeting_timeout_ms must be positive");
  }
  if (tts_timeout_ms_ <= 0) {
    throw std::runtime_error("tts_timeout_ms must be positive");
  }
  capture_chunk_frames_ = 16000 * chunk_ms / 1000;

  if (greeting_pcm_.empty()) {
    greeting_pcm_ = ament_index_cpp::get_package_share_directory("wheeltec_voice_offline") +
                    "/assets/greeting.pcm";
  }
}

void OfflineVoiceNode::AwakeCallback(const std_msgs::msg::Int8::SharedPtr msg) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (msg->data != 0) {
    if (sm_.OnWake()) {
      RCLCPP_INFO(get_logger(), "awake -> greeting");
      playback_->Abort();
      cv_.notify_all();
    }
    return;
  }
  if (sm_.OnSleep()) {
    RCLCPP_INFO(get_logger(), "sleep -> idle");
    speech_queue_.clear();
    playback_->Abort();
    cv_.notify_all();
  }
}

void OfflineVoiceNode::VoiceFlagCallback(const std_msgs::msg::Int8::SharedPtr msg) {
  voice_flag_.store(msg->data);
}

void OfflineVoiceNode::FeedbackCallback(const std_msgs::msg::String::SharedPtr msg) {
  if (msg->data.empty()) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (sm_.state() == VoiceState::kIdle) {
    speech_queue_.push_back(msg->data);
    RCLCPP_INFO(get_logger(), "speaking (idle, no listening): %s", msg->data.c_str());
    cv_.notify_all();
    return;
  }
  speech_queue_.push_back(msg->data);
  if (sm_.state() == VoiceState::kGreeting) {
    RCLCPP_INFO(get_logger(), "queued feedback until greeting ends: %s", msg->data.c_str());
    return;
  }
  if (sm_.OnSpeechRequested()) {
    RCLCPP_INFO(get_logger(), "speaking: %s", msg->data.c_str());
    cv_.notify_all();
  }
}

void OfflineVoiceNode::CaptureLoop() {
  std::vector<int16_t> pcm(static_cast<std::size_t>(capture_chunk_frames_));
  while (rclcpp::ok()) {
    VoiceState state;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      if (shutdown_) {
        break;
      }
      state = sm_.state();
      if (state == VoiceState::kIdle || state == VoiceState::kSpeaking) {
        cv_.wait_for(lock, std::chrono::milliseconds(50), [this] { return shutdown_; });
        if (shutdown_) {
          break;
        }
        state = sm_.state();
      }
    }

    if (state == VoiceState::kIdle) {
      capture_->Close();
      continue;
    }

    if (state == VoiceState::kGreeting) {
      capture_->Close();
      bool played = false;
      {
        std::lock_guard<std::mutex> audio_lock(audio_mutex_);
        bool should_play = false;
        {
          std::lock_guard<std::mutex> lock(mutex_);
          if (sm_.state() == VoiceState::kGreeting && !shutdown_) {
            playback_->ResetAbort();
            should_play = true;
          }
        }
        if (should_play) {
          played = greeting_->Play(greeting_pcm_, greeting_text_, greeting_timeout_ms_);
        }
      }
      RCLCPP_INFO(get_logger(), "greeting %s", played ? "played" : "skipped (no audio)");
      std::lock_guard<std::mutex> lock(mutex_);
      if (sm_.state() == VoiceState::kGreeting) {
        sm_.OnGreetingDone();
        {
          std::lock_guard<std::mutex> asr_lock(asr_mutex_);
          asr_->Reset();
        }
        if (!speech_queue_.empty() && sm_.OnSpeechRequested()) {
          cv_.notify_all();
        }
      }
      continue;
    }

    if (!capture_->is_open() && !capture_->Open()) {
      bool stopping = false;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping = shutdown_;
      }
      if (stopping || !rclcpp::ok()) {
        break;
      }
      RCLCPP_FATAL(get_logger(), "cannot open capture device %s, shutting down",
                   mic_device_.c_str());
      rclcpp::shutdown();
      break;
    }

    const int frames = capture_->Read(pcm.data(), capture_chunk_frames_);
    if (frames <= 0) {
      continue;
    }
    if (state == VoiceState::kSpeaking) {
      continue;  // drain and discard while speaking
    }

    const auto floats = Int16ToFloat(pcm.data(), static_cast<std::size_t>(frames));
    std::string text;
    {
      std::lock_guard<std::mutex> asr_lock(asr_mutex_);
      text = asr_->Accept(floats.data(), static_cast<int32_t>(floats.size()));
    }
    if (text.empty()) {
      continue;
    }
    if (IsWakeWordOnly(text, wake_words_)) {
      RCLCPP_INFO(get_logger(), "drop wake-word-only utterance: %s", text.c_str());
      continue;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (sm_.state() != VoiceState::kListening) {
      RCLCPP_INFO(get_logger(), "drop utterance (state changed): %s", text.c_str());
      continue;
    }
    std_msgs::msg::String out;
    out.data = text;
    words_pub_->publish(out);
    RCLCPP_INFO(get_logger(), "published voice_words: %s", text.c_str());
  }
  if (capture_) {
    capture_->Close();
  }
}

void OfflineVoiceNode::SpeechLoop() {
  while (rclcpp::ok()) {
    std::string text;
    VoiceState state_at_dequeue = VoiceState::kIdle;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this] {
        return shutdown_ ||
               (!speech_queue_.empty() &&
                (sm_.state() == VoiceState::kSpeaking || sm_.state() == VoiceState::kIdle));
      });
      if (shutdown_) {
        break;
      }
      state_at_dequeue = sm_.state();
      text = std::move(speech_queue_.front());
      speech_queue_.pop_front();
    }

    bool synth_failed = false;
    {
      std::lock_guard<std::mutex> audio_lock(audio_mutex_);
      const auto samples = tts_->Synthesize(text);
      if (samples.empty()) {
        synth_failed = true;
      } else {
        bool should_play = false;
        {
          std::lock_guard<std::mutex> lock(mutex_);
          should_play = !shutdown_ && sm_.state() == state_at_dequeue;
          if (should_play) {
            playback_->ResetAbort();
          }
        }
        if (should_play) {
          playback_->Play(samples.data(), static_cast<int32_t>(samples.size()), tts_timeout_ms_);
        }
      }
    }
    if (synth_failed) {
      RCLCPP_WARN(get_logger(), "tts failed: %s", text.c_str());
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (shutdown_) {
      break;
    }
    if (sm_.state() == VoiceState::kSpeaking && speech_queue_.empty()) {
      sm_.OnSpeechDone();
      {
        std::lock_guard<std::mutex> asr_lock(asr_mutex_);
        asr_->Reset();
      }
      cv_.notify_all();
    }
  }
}

}  // namespace wheeltec_voice_offline
