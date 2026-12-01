#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/asr_engine.hpp"

namespace {

void Usage() {
  std::fprintf(stderr,
               "usage: asr_file_test --model-dir DIR --wav FILE [--num-threads N]\n");
}

bool ParseArgs(int argc, char ** argv, std::string & model_dir, std::string & wav,
               int & num_threads) {
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--model-dir") == 0 && i + 1 < argc) {
      model_dir = argv[++i];
    } else if (std::strcmp(argv[i], "--wav") == 0 && i + 1 < argc) {
      wav = argv[++i];
    } else if (std::strcmp(argv[i], "--num-threads") == 0 && i + 1 < argc) {
      num_threads = std::atoi(argv[++i]);
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", argv[i]);
      return false;
    }
  }
  return !model_dir.empty() && !wav.empty();
}

}

int main(int argc, char ** argv) {
  std::string model_dir;
  std::string wav;
  int num_threads = 2;
  if (!ParseArgs(argc, argv, model_dir, wav, num_threads)) {
    Usage();
    return 2;
  }

  const SherpaOnnxWave * wave = SherpaOnnxReadWave(wav.c_str());
  if (wave == nullptr) {
    std::fprintf(stderr, "failed to read wav: %s\n", wav.c_str());
    return 1;
  }
  if (wave->sample_rate != 16000) {
    std::fprintf(stderr, "expected 16 kHz wav, got %d\n", wave->sample_rate);
    SherpaOnnxFreeWave(wave);
    return 1;
  }

  wheeltec_voice_offline::AsrEngine::Options options;
  options.model_dir = model_dir;
  options.num_threads = num_threads;
  wheeltec_voice_offline::AsrEngine asr(options);
  if (!asr.ok()) {
    std::fprintf(stderr, "failed to create AsrEngine\n");
    SherpaOnnxFreeWave(wave);
    return 1;
  }

  const auto start = std::chrono::steady_clock::now();
  constexpr int32_t kChunk = 3200;  // 200 ms
  std::string final_text;
  for (int32_t offset = 0; offset < wave->num_samples; offset += kChunk) {
    const int32_t chunk = std::min(kChunk, wave->num_samples - offset);
    const std::string text = asr.Accept(wave->samples + offset, chunk);
    if (!text.empty()) {
      std::printf("endpoint: %s\n", text.c_str());
      final_text = text;
    }
  }

  const std::vector<float> silence(16000 * 2, 0.0f);  // 2 s trailing silence
  for (int32_t offset = 0; offset + kChunk <= static_cast<int32_t>(silence.size());
       offset += kChunk) {
    const std::string text = asr.Accept(silence.data() + offset, kChunk);
    if (!text.empty()) {
      std::printf("endpoint: %s\n", text.c_str());
      final_text = text;
      break;
    }
  }

  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  const double audio = static_cast<double>(wave->num_samples) / 16000.0;
  std::printf("final: %s\n", final_text.c_str());
  if (audio > 0.0) {
    std::printf("audio %.3fs wall %.3fs rtf %.3f\n", audio, wall, wall / audio);
  } else {
    std::printf("audio %.3fs wall %.3fs rtf n/a\n", audio, wall);
  }

  SherpaOnnxFreeWave(wave);
  return final_text.empty() ? 1 : 0;
}
