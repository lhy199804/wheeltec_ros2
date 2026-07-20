# -*- coding: utf-8 -*-
"""WAV 文件写入工具。"""
import struct
import wave


def write_wav(path: str, pcm_data: bytes, sample_rate: int = 16000, channels: int = 1,
              sample_width: int = 2) -> None:
    """把 PCM 数据写入标准 WAV 文件。

    Args:
        path: 输出 WAV 文件路径。
        pcm_data: PCM 音频数据（小端 16bit）。
        sample_rate: 采样率，默认 16000。
        channels: 声道数，默认 1（单声道）。
        sample_width: 采样位宽（字节），默认 2（16bit）。
    """
    with wave.open(path, "wb") as wav_file:
        wav_file.setnchannels(channels)
        wav_file.setsampwidth(sample_width)
        wav_file.setframerate(sample_rate)
        wav_file.writeframes(pcm_data)
