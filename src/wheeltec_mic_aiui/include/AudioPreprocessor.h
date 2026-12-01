#ifndef SRC_WHEELTEC_MIC_AIUI_AUDIO_PREPROCESSOR_H_
#define SRC_WHEELTEC_MIC_AIUI_AUDIO_PREPROCESSOR_H_

#include <cstdint>
#include <cmath>
#include <algorithm>

namespace aiui_v2 {

/**
 * 轻量级音频预处理：自动增益控制（AGC）+ 噪声门。
 * 纯 C++ 实现，不依赖外部库，用于提升小音量语音的识别率。
 */
class AudioPreprocessor {
public:
    AudioPreprocessor();

    /**
     * 配置参数
     * @param target_rms 目标 RMS（归一化到 0~1），默认 0.1
     * @param max_gain 最大允许增益，默认 20.0
     * @param noise_gate_rms 噪声门限，低于此值会被衰减，默认 0.005
     * @param attack 增益上升平滑系数 0~1，越大越快，默认 0.3
     * @param release 增益下降平滑系数 0~1，越大越快，默认 0.1
     */
    void configure(float target_rms, float max_gain, float noise_gate_rms,
                   float attack, float release);

    /**
     * 处理 16-bit 单声道 PCM 数据（in-place）。
     * @param pcm_data 音频数据指针
     * @param bytes 字节数，必须是 2 的倍数
     */
    void process(char* pcm_data, int bytes);

    /**
     * 获取当前应用的增益（用于调试）。
     */
    float currentGain() const { return current_gain_; }

private:
    float target_rms_;
    float max_gain_;
    float noise_gate_rms_;
    float attack_;
    float release_;
    float current_gain_;

    float computeRMS(const int16_t* samples, int sample_count) const;
};

}  // namespace aiui_v2

#endif  // SRC_WHEELTEC_MIC_AIUI_AUDIO_PREPROCESSOR_H_
