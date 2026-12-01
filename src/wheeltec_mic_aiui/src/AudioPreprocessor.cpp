#include "AudioPreprocessor.h"
#include <iostream>

namespace aiui_v2 {

AudioPreprocessor::AudioPreprocessor()
    : target_rms_(0.1f),
      max_gain_(20.0f),
      noise_gate_rms_(0.005f),
      attack_(0.3f),
      release_(0.1f),
      current_gain_(1.0f) {}

void AudioPreprocessor::configure(float target_rms, float max_gain,
                                  float noise_gate_rms, float attack,
                                  float release) {
    target_rms_ = target_rms;
    max_gain_ = max_gain;
    noise_gate_rms_ = noise_gate_rms;
    attack_ = attack;
    release_ = release;
}

float AudioPreprocessor::computeRMS(const int16_t* samples,
                                    int sample_count) const {
    if (sample_count <= 0) return 0.0f;

    double sum_sq = 0.0;
    for (int i = 0; i < sample_count; ++i) {
        double s = static_cast<double>(samples[i]) / 32768.0;
        sum_sq += s * s;
    }
    return static_cast<float>(std::sqrt(sum_sq / sample_count));
}

void AudioPreprocessor::process(char* pcm_data, int bytes) {
    if (bytes <= 0 || (bytes % 2) != 0) return;

    int sample_count = bytes / 2;
    int16_t* samples = reinterpret_cast<int16_t*>(pcm_data);

    float rms = computeRMS(samples, sample_count);

    // 噪声门：若信号极弱，直接衰减并返回，避免放大底噪。
    if (rms < noise_gate_rms_) {
        float attenuation = 0.1f;
        for (int i = 0; i < sample_count; ++i) {
            int32_t scaled = static_cast<int32_t>(samples[i] * attenuation);
            samples[i] = static_cast<int16_t>(
                std::max(-32768, std::min(32767, scaled)));
        }
        return;
    }

    // 计算目标增益，并做平滑。
    float desired_gain = target_rms_ / (rms + 1e-6f);
    desired_gain = std::min(desired_gain, max_gain_);

    float alpha = (desired_gain > current_gain_) ? attack_ : release_;
    current_gain_ = current_gain_ + alpha * (desired_gain - current_gain_);

    // 应用增益并防止削波。
    for (int i = 0; i < sample_count; ++i) {
        int32_t scaled = static_cast<int32_t>(samples[i] * current_gain_);
        samples[i] = static_cast<int16_t>(
            std::max(-32768, std::min(32767, scaled)));
    }
}

}  // namespace aiui_v2
