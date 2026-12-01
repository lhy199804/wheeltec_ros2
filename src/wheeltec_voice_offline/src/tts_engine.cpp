#include "wheeltec_voice_offline/tts_engine.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wheeltec_voice_offline {
namespace {

std::string ResolveModelPath(const std::string & model_dir) {
  const std::string default_path = model_dir + "/model.onnx";
  std::error_code ec;
  if (std::filesystem::is_regular_file(default_path, ec)) {
    return default_path;
  }
  std::vector<std::string> candidates;
  std::error_code iter_ec;
  std::filesystem::directory_iterator it(model_dir, iter_ec);
  const std::filesystem::directory_iterator end;
  for (; !iter_ec && it != end; it.increment(iter_ec)) {
    std::error_code file_ec;
    if (it->is_regular_file(file_ec) && !file_ec && it->path().extension() == ".onnx") {
      candidates.push_back(it->path().string());
    }
  }
  if (!iter_ec && candidates.size() == 1) {
    return candidates.front();
  }
  std::fprintf(stderr, "TtsEngine: cannot resolve model .onnx in %s\n", model_dir.c_str());
  if (iter_ec) {
    std::fprintf(stderr, "  traversal error: %s\n", iter_ec.message().c_str());
  }
  for (const auto & c : candidates) {
    std::fprintf(stderr, "  candidate: %s\n", c.c_str());
  }
  return {};
}

std::string ResolveZipVoiceFile(const std::string & explicit_path,
                                const std::string & model_dir,
                                const std::string & int8_name,
                                const std::string & fp32_name) {
  if (!explicit_path.empty()) {
    return explicit_path;
  }
  std::error_code ec;
  const std::string int8_path = model_dir + "/" + int8_name;
  if (std::filesystem::is_regular_file(int8_path, ec)) {
    return int8_path;
  }
  const std::string fp32_path = model_dir + "/" + fp32_name;
  if (std::filesystem::is_regular_file(fp32_path, ec)) {
    return fp32_path;
  }
  return int8_path;
}

std::string ResolveVocoder(const std::string & explicit_path, const std::string & model_dir) {
  if (!explicit_path.empty()) {
    return explicit_path;
  }
  std::error_code ec;
  const std::string local = model_dir + "/vocos_24khz.onnx";
  if (std::filesystem::is_regular_file(local, ec)) {
    return local;
  }
  const std::string parent_path = std::filesystem::path(model_dir).parent_path().string();
  if (!parent_path.empty()) {
    const std::string sibling = parent_path + "/vocos_24khz.onnx";
    if (std::filesystem::is_regular_file(sibling, ec)) {
      return sibling;
    }
  }
  return local;
}

std::string ReadTrimmed(const std::string & path) {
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

const char * TtsModelTypeName(TtsModelType type) {
  switch (type) {
    case TtsModelType::kAuto:
      return "auto";
    case TtsModelType::kVits:
      return "vits";
    case TtsModelType::kZipVoice:
      return "zipvoice";
  }
  return "unknown";
}

TtsModelType DetectTtsModelType(const std::string & model_dir) {
  std::error_code ec;
  const auto has = [&ec, &model_dir](const char * name) {
    return std::filesystem::is_regular_file(model_dir + "/" + name, ec);
  };
  if ((has("encoder.int8.onnx") && has("decoder.int8.onnx")) ||
      (has("encoder.onnx") && has("decoder.onnx"))) {
    return TtsModelType::kZipVoice;
  }
  return TtsModelType::kVits;
}

TtsEngine::TtsEngine(const Options & options) {
  speaker_id_ = options.speaker_id;
  speed_ = options.speed > 0.0f ? options.speed : 1.0f;
  num_steps_ = options.num_steps;
  if (options.model_dir.empty() && options.model.empty()) {
    std::fprintf(stderr, "TtsEngine: model_dir is empty\n");
    return;
  }

  std::string base_dir = options.model_dir;
  if (base_dir.empty()) {
    base_dir = std::filesystem::path(options.model).parent_path().string();
    if (base_dir.empty()) {
      base_dir = ".";
    }
  }

  model_type_ = options.model_type;
  if (model_type_ == TtsModelType::kAuto) {
    model_type_ = options.model_dir.empty() ? TtsModelType::kVits
                                            : DetectTtsModelType(options.model_dir);
  }

  SherpaOnnxOfflineTtsConfig config;
  std::memset(&config, 0, sizeof(config));
  config.model.num_threads = options.num_threads;
  config.model.provider = "cpu";
  config.model.debug = options.debug ? 1 : 0;

  bool missing = false;
  auto report_missing = [&missing](const std::string & path, const char * what) {
    if (!missing) {
      std::fprintf(stderr, "TtsEngine: missing model files:\n");
      missing = true;
    }
    std::fprintf(stderr, "  missing %s: %s\n", what, path.c_str());
  };
  std::error_code ec;

  // These must outlive the branch: SherpaOnnxCreateOfflineTts() reads the
  // config pointers below.
  std::string vits_model;
  std::string tokens_path;
  std::string lexicon_path;
  std::string dict_dir;
  std::string encoder_path;
  std::string decoder_path;
  std::string vocoder_path;
  std::string lexicon_list;

  if (model_type_ == TtsModelType::kVits) {
    vits_model = options.model;
    if (vits_model.empty()) {
      vits_model = ResolveModelPath(options.model_dir);
      if (vits_model.empty()) {
        return;
      }
    }
    tokens_path = options.tokens.empty() ? base_dir + "/tokens.txt" : options.tokens;
    lexicon_path = options.lexicon.empty() ? base_dir + "/lexicon.txt" : options.lexicon;
    // dict_dir is an unused legacy field in the sherpa-onnx VITS config; pass it
    // only when explicitly requested or when the conventional directory exists.
    dict_dir = options.dict_dir;

    if (!std::filesystem::is_regular_file(vits_model, ec)) {
      report_missing(vits_model, "model");
    }
    if (!std::filesystem::is_regular_file(tokens_path, ec)) {
      report_missing(tokens_path, "tokens");
    }
    if (!std::filesystem::is_regular_file(lexicon_path, ec)) {
      report_missing(lexicon_path, "lexicon");
    }
    if (missing) {
      std::fprintf(stderr, "TtsEngine: model_dir=%s\n", options.model_dir.c_str());
      return;
    }

    if (dict_dir.empty()) {
      const std::string default_dict = base_dir + "/dict";
      if (std::filesystem::is_directory(default_dict, ec)) {
        dict_dir = default_dict;
      }
    }

    config.model.vits.model = vits_model.c_str();
    config.model.vits.tokens = tokens_path.c_str();
    config.model.vits.lexicon = lexicon_path.c_str();
    config.model.vits.dict_dir = dict_dir.c_str();  // empty string -> unused
    config.model.vits.noise_scale = options.noise_scale;
    config.model.vits.noise_scale_w = options.noise_scale_w;
    config.model.vits.length_scale = options.speed > 0.0f ? 1.0f / options.speed : 1.0f;
    config.max_num_sentences = 2;
  } else {
    tokens_path = options.tokens.empty() ? base_dir + "/tokens.txt" : options.tokens;
    lexicon_path = options.lexicon.empty() ? base_dir + "/lexicon.txt" : options.lexicon;
    lexicon_list = lexicon_path;

    std::vector<std::string> lexicon_dirs{base_dir};
    const std::string parent_dir = std::filesystem::path(base_dir).parent_path().string();
    if (!parent_dir.empty()) {
      lexicon_dirs.push_back(parent_dir);
    }
    for (const auto & dir : lexicon_dirs) {
      const std::string en_lexicon = dir + "/lexicon-en-us.txt";
      if (std::filesystem::is_regular_file(en_lexicon, ec)) {
        lexicon_list += "," + en_lexicon;
        break;
      }
    }

    encoder_path =
        ResolveZipVoiceFile(options.encoder, base_dir, "encoder.int8.onnx", "encoder.onnx");
    decoder_path =
        ResolveZipVoiceFile(options.decoder, base_dir, "decoder.int8.onnx", "decoder.onnx");
    vocoder_path = ResolveVocoder(options.vocoder, base_dir);

    if (!std::filesystem::is_regular_file(tokens_path, ec)) {
      report_missing(tokens_path, "tokens");
    }
    if (!std::filesystem::is_regular_file(lexicon_path, ec)) {
      report_missing(lexicon_path, "lexicon");
    }
    if (!std::filesystem::is_regular_file(encoder_path, ec)) {
      report_missing(encoder_path, "encoder");
    }
    if (!std::filesystem::is_regular_file(decoder_path, ec)) {
      report_missing(decoder_path, "decoder");
    }
    if (!std::filesystem::is_regular_file(vocoder_path, ec)) {
      report_missing(vocoder_path, "vocoder");
    }

    std::string reference_text = options.reference_text;
    if (reference_text.empty() && !options.reference_wav.empty()) {
      const std::string sibling =
          std::filesystem::path(options.reference_wav).replace_extension(".txt").string();
      reference_text = ReadTrimmed(sibling);
    }
    if (options.reference_wav.empty()) {
      report_missing(options.reference_wav, "reference_wav");
    } else if (!std::filesystem::is_regular_file(options.reference_wav, ec)) {
      report_missing(options.reference_wav, "reference_wav");
    }
    if (reference_text.empty()) {
      if (!missing) {
        std::fprintf(stderr, "TtsEngine: missing model files:\n");
        missing = true;
      }
      std::fprintf(stderr,
                   "  missing reference text: pass reference_text or a sibling .txt of %s\n",
                   options.reference_wav.c_str());
    }
    if (missing) {
      std::fprintf(stderr, "TtsEngine: model_dir=%s\n", options.model_dir.c_str());
      return;
    }

    const SherpaOnnxWave * wave = SherpaOnnxReadWave(options.reference_wav.c_str());
    if (wave == nullptr) {
      std::fprintf(stderr, "TtsEngine: failed to read reference wav: %s\n",
                   options.reference_wav.c_str());
      return;
    }
    reference_audio_.assign(wave->samples, wave->samples + wave->num_samples);
    reference_sample_rate_ = wave->sample_rate;
    reference_text_ = reference_text;
    SherpaOnnxFreeWave(wave);
    if (reference_audio_.empty() || reference_sample_rate_ <= 0) {
      std::fprintf(stderr, "TtsEngine: reference wav is empty: %s\n",
                   options.reference_wav.c_str());
      reference_audio_.clear();
      return;
    }
    const double seconds =
        static_cast<double>(reference_audio_.size()) / reference_sample_rate_;
    if (seconds > 10.0) {
      std::fprintf(stderr,
                   "TtsEngine: warning: reference wav is %.1fs; sherpa-onnx may truncate it\n",
                   seconds);
    }

    config.model.zipvoice.tokens = tokens_path.c_str();
    config.model.zipvoice.encoder = encoder_path.c_str();
    config.model.zipvoice.decoder = decoder_path.c_str();
    config.model.zipvoice.vocoder = vocoder_path.c_str();
    config.model.zipvoice.data_dir = "";
    config.model.zipvoice.lexicon = lexicon_list.c_str();
    config.model.zipvoice.feat_scale = options.feat_scale;
    config.model.zipvoice.t_shift = options.t_shift;
    config.model.zipvoice.target_rms = options.target_rms;
    config.model.zipvoice.guidance_scale = options.guidance_scale;
    config.max_num_sentences = 1;
  }

  tts_ = SherpaOnnxCreateOfflineTts(&config);
  if (tts_ == nullptr) {
    std::fprintf(stderr, "TtsEngine: failed to create TTS (model_type=%s, model_dir=%s)\n",
                 TtsModelTypeName(model_type_), options.model_dir.c_str());
    return;
  }
  model_sample_rate_ = SherpaOnnxOfflineTtsSampleRate(tts_);
  if (model_sample_rate_ <= 0) {
    std::fprintf(stderr, "TtsEngine: invalid model sample rate %d\n", model_sample_rate_);
    SherpaOnnxDestroyOfflineTts(tts_);
    tts_ = nullptr;
    model_sample_rate_ = 0;
    return;
  }
  if (model_type_ == TtsModelType::kVits) {
    const int32_t num_speakers = SherpaOnnxOfflineTtsNumSpeakers(tts_);
    if (speaker_id_ < 0 || speaker_id_ >= num_speakers) {
      std::fprintf(stderr,
                   "TtsEngine: speaker_id %d out of range [0, %d) for this model\n",
                   speaker_id_, num_speakers);
      SherpaOnnxDestroyOfflineTts(tts_);
      tts_ = nullptr;
      model_sample_rate_ = 0;
      return;
    }
  }
  std::fprintf(stderr, "TtsEngine: model_type=%s dir=%s model_sample_rate=%d\n",
               TtsModelTypeName(model_type_), options.model_dir.c_str(), model_sample_rate_);
}

TtsEngine::~TtsEngine() {
  if (tts_ != nullptr) {
    SherpaOnnxDestroyOfflineTts(tts_);
  }
}

std::vector<float> TtsEngine::Synthesize(const std::string & text) {
  if (tts_ == nullptr || text.empty()) {
    return {};
  }
  SherpaOnnxGenerationConfig config;
  std::memset(&config, 0, sizeof(config));
  config.silence_scale = 0.2f;
  if (model_type_ == TtsModelType::kZipVoice) {
    config.speed = speed_;
    config.sid = 0;
    config.num_steps = num_steps_;
    config.reference_audio = reference_audio_.data();
    config.reference_audio_len = static_cast<int32_t>(reference_audio_.size());
    config.reference_sample_rate = reference_sample_rate_;
    config.reference_text = reference_text_.c_str();
  } else {
    config.speed = 1.0f;
    config.sid = speaker_id_;
  }

  const SherpaOnnxGeneratedAudio * audio =
      SherpaOnnxOfflineTtsGenerateWithConfig(tts_, text.c_str(), &config, nullptr, nullptr);
  std::unique_ptr<const SherpaOnnxGeneratedAudio,
                  void (*)(const SherpaOnnxGeneratedAudio *)>
      guard(audio, &SherpaOnnxDestroyOfflineTtsGeneratedAudio);
  if (audio == nullptr || audio->samples == nullptr || audio->n <= 0) {
    std::fprintf(stderr, "TtsEngine: synthesis failed for: %s\n", text.c_str());
    return {};
  }
  std::vector<float> samples(audio->samples, audio->samples + audio->n);
  if (model_sample_rate_ != 16000) {
    samples = ResampleLinear(samples.data(), samples.size(), model_sample_rate_, 16000);
  }
  return samples;
}

}  // namespace wheeltec_voice_offline
