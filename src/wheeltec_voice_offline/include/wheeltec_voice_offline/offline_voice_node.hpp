#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/int8.hpp>
#include <std_msgs/msg/string.hpp>

#include "wheeltec_voice_offline/alsa_capture.hpp"
#include "wheeltec_voice_offline/alsa_playback.hpp"
#include "wheeltec_voice_offline/asr_engine.hpp"
#include "wheeltec_voice_offline/greeting_player.hpp"
#include "wheeltec_voice_offline/tts_engine.hpp"
#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wheeltec_voice_offline {

class OfflineVoiceNode : public rclcpp::Node {
 public:
  OfflineVoiceNode();
  ~OfflineVoiceNode() override;

 private:
  void LoadParameters();
  void AwakeCallback(const std_msgs::msg::Int8::SharedPtr msg);
  void VoiceFlagCallback(const std_msgs::msg::Int8::SharedPtr msg);
  void FeedbackCallback(const std_msgs::msg::String::SharedPtr msg);
  void CaptureLoop();
  void SpeechLoop();

  std::string mic_device_;
  std::string speaker_device_;
  AsrEngine::Options asr_options_;
  TtsEngine::Options tts_options_;
  TtsModelType tts_model_type_resolved_{TtsModelType::kVits};
  std::string greeting_pcm_;
  std::string greeting_text_;
  int greeting_timeout_ms_{3000};
  int tts_timeout_ms_{30000};
  int capture_chunk_frames_{1600};
  std::vector<std::string> wake_words_;

  std::unique_ptr<AsrEngine> asr_;
  std::unique_ptr<TtsEngine> tts_;
  std::unique_ptr<AlsaPlayback> playback_;
  std::unique_ptr<AlsaCapture> capture_;
  std::unique_ptr<GreetingPlayer> greeting_;

  VoiceStateMachine sm_;
  std::mutex mutex_;
  std::mutex asr_mutex_;
  std::mutex audio_mutex_;  // serializes TTS synthesis and playback across threads
  std::condition_variable cv_;
  std::deque<std::string> speech_queue_;
  bool shutdown_{false};
  // wheeltec_mic publishes 1 once after serial init; it is not a continuous gate.
  std::atomic<int> voice_flag_{1};
  std::thread capture_thread_;
  std::thread speech_thread_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr words_pub_;
  rclcpp::Subscription<std_msgs::msg::Int8>::SharedPtr awake_sub_;
  rclcpp::Subscription<std_msgs::msg::Int8>::SharedPtr voice_flag_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr feedback_sub_;
};

}  // namespace wheeltec_voice_offline
