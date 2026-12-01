#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/audio_util.hpp"
#include "wheeltec_voice_offline/tts_engine.hpp"

namespace {

void Usage() {
  std::fprintf(
      stderr,
      "usage: tts_file_test --model-dir DIR --text TEXT --output out.wav "
      "[--raw out.pcm] [--speed 1.0] [--sid N] [--num-threads N] "
      "[--model-type auto|vits|zipvoice] [--encoder FILE] [--decoder FILE] "
      "[--vocoder FILE] [--reference-wav FILE] [--reference-text TEXT] "
      "[--num-steps N] [--guidance-scale F] [--target-rms F] [--feat-scale F] "
      "[--t-shift F] [--debug]\n");
}

bool ParseFloat(const char * arg, float & out) {
  char * end = nullptr;
  out = std::strtof(arg, &end);
  return end != arg && *end == '\0';
}

bool ParseInt(const char * arg, int & out) {
  char * end = nullptr;
  const long value = std::strtol(arg, &end, 10);
  if (end == arg || *end != '\0' || value < 0 || value > 100000) {
    return false;
  }
  out = static_cast<int>(value);
  return true;
}

}  // namespace

int main(int argc, char ** argv) {
  std::string model_dir;
  std::string text;
  std::string output;
  std::string raw;
  float speed = 1.0f;
  int num_threads = 2;
  int sid = 0;
  wheeltec_voice_offline::TtsEngine::Options options;

  for (int i = 1; i < argc; ++i) {
    const char * arg = argv[i];
    const bool has_value = i + 1 < argc;
    if (std::strcmp(arg, "--model-dir") == 0 && has_value) {
      model_dir = argv[++i];
    } else if (std::strcmp(arg, "--text") == 0 && has_value) {
      text = argv[++i];
    } else if (std::strcmp(arg, "--output") == 0 && has_value) {
      output = argv[++i];
    } else if (std::strcmp(arg, "--raw") == 0 && has_value) {
      raw = argv[++i];
    } else if (std::strcmp(arg, "--speed") == 0 && has_value) {
      if (!ParseFloat(argv[++i], speed) || !(speed > 0.0f)) {
        std::fprintf(stderr, "invalid --speed: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--sid") == 0 && has_value) {
      if (!ParseInt(argv[++i], sid) || sid > 10000) {
        std::fprintf(stderr, "invalid --sid: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--num-threads") == 0 && has_value) {
      if (!ParseInt(argv[++i], num_threads) || num_threads < 1) {
        std::fprintf(stderr, "invalid --num-threads: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--model-type") == 0 && has_value) {
      const std::string value = argv[++i];
      if (value == "auto") {
        options.model_type = wheeltec_voice_offline::TtsModelType::kAuto;
      } else if (value == "vits") {
        options.model_type = wheeltec_voice_offline::TtsModelType::kVits;
      } else if (value == "zipvoice") {
        options.model_type = wheeltec_voice_offline::TtsModelType::kZipVoice;
      } else {
        std::fprintf(stderr, "invalid --model-type: %s\n", value.c_str());
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--encoder") == 0 && has_value) {
      options.encoder = argv[++i];
    } else if (std::strcmp(arg, "--decoder") == 0 && has_value) {
      options.decoder = argv[++i];
    } else if (std::strcmp(arg, "--vocoder") == 0 && has_value) {
      options.vocoder = argv[++i];
    } else if (std::strcmp(arg, "--reference-wav") == 0 && has_value) {
      options.reference_wav = argv[++i];
    } else if (std::strcmp(arg, "--reference-text") == 0 && has_value) {
      options.reference_text = argv[++i];
    } else if (std::strcmp(arg, "--num-steps") == 0 && has_value) {
      if (!ParseInt(argv[++i], options.num_steps) || options.num_steps < 1) {
        std::fprintf(stderr, "invalid --num-steps: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--guidance-scale") == 0 && has_value) {
      if (!ParseFloat(argv[++i], options.guidance_scale) ||
          !(options.guidance_scale > 0.0f)) {
        std::fprintf(stderr, "invalid --guidance-scale: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--target-rms") == 0 && has_value) {
      if (!ParseFloat(argv[++i], options.target_rms) || !(options.target_rms > 0.0f)) {
        std::fprintf(stderr, "invalid --target-rms: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--feat-scale") == 0 && has_value) {
      if (!ParseFloat(argv[++i], options.feat_scale) || !(options.feat_scale > 0.0f)) {
        std::fprintf(stderr, "invalid --feat-scale: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--t-shift") == 0 && has_value) {
      if (!ParseFloat(argv[++i], options.t_shift) || !(options.t_shift > 0.0f)) {
        std::fprintf(stderr, "invalid --t-shift: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(arg, "--debug") == 0) {
      options.debug = true;
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", arg);
      Usage();
      return 2;
    }
  }
  if (model_dir.empty() || text.empty() || output.empty()) {
    Usage();
    return 2;
  }

  options.model_dir = model_dir;
  options.speed = speed;
  options.num_threads = num_threads;
  options.speaker_id = sid;
  const wheeltec_voice_offline::TtsModelType requested_type = options.model_type;
  wheeltec_voice_offline::TtsEngine tts(options);
  if (!tts.ok()) {
    std::fprintf(stderr, "failed to create TtsEngine\n");
    return 1;
  }

  const auto start = std::chrono::steady_clock::now();
  const std::vector<float> samples = tts.Synthesize(text);
  const double wall =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  if (samples.empty()) {
    std::fprintf(stderr, "synthesis returned no samples\n");
    return 1;
  }

  if (SherpaOnnxWriteWave(samples.data(), static_cast<int32_t>(samples.size()),
                          tts.SampleRate(), output.c_str()) == 0) {
    std::fprintf(stderr, "failed to write %s\n", output.c_str());
    return 1;
  }

  if (!raw.empty()) {
    const auto pcm = wheeltec_voice_offline::FloatToInt16(samples.data(), samples.size());
    std::ofstream f(raw, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char *>(pcm.data()),
            static_cast<std::streamsize>(pcm.size() * sizeof(int16_t)));
    if (!f) {
      std::fprintf(stderr, "failed to write %s\n", raw.c_str());
      return 1;
    }
  }

  const double duration = static_cast<double>(samples.size()) / tts.SampleRate();
  std::printf(
      "model_type %s model_sample_rate %d samples %zu sample_rate %d "
      "duration %.3fs wall %.3fs rtf %.3f\n",
      wheeltec_voice_offline::TtsModelTypeName(requested_type), tts.ModelSampleRate(),
      samples.size(), tts.SampleRate(), duration, wall, wall / duration);
  return 0;
}
