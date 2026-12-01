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
  std::fprintf(stderr,
               "usage: tts_file_test --model-dir DIR --text TEXT --output out.wav "
               "[--raw out.pcm] [--speed 1.0] [--sid N] [--num-threads N]\n");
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
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--model-dir") == 0 && i + 1 < argc) {
      model_dir = argv[++i];
    } else if (std::strcmp(argv[i], "--text") == 0 && i + 1 < argc) {
      text = argv[++i];
    } else if (std::strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
      output = argv[++i];
    } else if (std::strcmp(argv[i], "--raw") == 0 && i + 1 < argc) {
      raw = argv[++i];
    } else if (std::strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
      char * end = nullptr;
      speed = std::strtof(argv[++i], &end);
      if (end == argv[i] || *end != '\0' || !(speed > 0.0f)) {
        std::fprintf(stderr, "invalid --speed: %s\n", argv[i]);
        Usage();
        return 2;
      }
    } else if (std::strcmp(argv[i], "--sid") == 0 && i + 1 < argc) {
      char * end = nullptr;
      const long value = std::strtol(argv[++i], &end, 10);
      if (end == argv[i] || *end != '\0' || value < 0 || value > 10000) {
        std::fprintf(stderr, "invalid --sid: %s\n", argv[i]);
        Usage();
        return 2;
      }
      sid = static_cast<int>(value);
    } else if (std::strcmp(argv[i], "--num-threads") == 0 && i + 1 < argc) {
      char * end = nullptr;
      const long value = std::strtol(argv[++i], &end, 10);
      if (end == argv[i] || *end != '\0' || value < 1) {
        std::fprintf(stderr, "invalid --num-threads: %s\n", argv[i]);
        Usage();
        return 2;
      }
      num_threads = static_cast<int>(value);
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", argv[i]);
      Usage();
      return 2;
    }
  }
  if (model_dir.empty() || text.empty() || output.empty()) {
    Usage();
    return 2;
  }

  wheeltec_voice_offline::TtsEngine::Options options;
  options.model_dir = model_dir;
  options.speed = speed;
  options.num_threads = num_threads;
  options.speaker_id = sid;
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
  std::printf("samples %zu sample_rate %d duration %.3fs wall %.3fs rtf %.3f\n",
              samples.size(), tts.SampleRate(), duration, wall, wall / duration);
  return 0;
}
