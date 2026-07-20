# -*- coding: utf-8 -*-
"""讯飞在线语音合成封装。"""
import base64
import os
from typing import Optional

from xfyunsdkspeech.tts_client import TtsClient, TtsError

from tts_api.wav_utils import write_wav


class SynthesisError(Exception):
    """合成失败异常。"""
    pass


def _check_text_length(text: str, max_bytes: int = 8000) -> None:
    """检查文本长度是否超过 API 限制。"""
    length = len(text.encode("utf-8"))
    if length > max_bytes:
        raise SynthesisError(f"待合成文本过长：{length} 字节，超过 {max_bytes} 字节限制")


def synthesize_to_file(
    text: str,
    output_path: str,
    appid: str,
    api_key: str,
    api_secret: str,
    vcn: str = "xiaoyan",
    speed: int = 50,
    volume: int = 50,
    pitch: int = 50,
    sample_rate: int = 16000,
    rdn: str = "0",
) -> str:
    """调用讯飞在线语音合成 API，把文本合成并保存为 WAV 文件。

    Args:
        text: 待合成文本。
        output_path: 输出 WAV 文件完整路径。
        appid: 讯飞 APPID。
        api_key: 讯飞 APIKey。
        api_secret: 讯飞 APISecret。
        vcn: 发音人，默认 xiaoyan。
        speed: 语速 [0, 100]，默认 50。
        volume: 音量 [0, 100]，默认 50。
        pitch: 音高 [0, 100]，默认 50。
        sample_rate: 采样率，仅支持 8000 或 16000，默认 16000。
        rdn: 数字发音方式，默认 "0"。

    Returns:
        保存后的 WAV 文件路径。

    Raises:
        SynthesisError: 合成失败时抛出。
    """
    if not text or not text.strip():
        raise SynthesisError("待合成文本为空")

    _check_text_length(text)

    if sample_rate not in (8000, 16000):
        raise SynthesisError(f"不支持的采样率：{sample_rate}，仅支持 8000 或 16000")

    output_dir = os.path.dirname(output_path)
    if output_dir:
        os.makedirs(output_dir, exist_ok=True)

    try:
        client = TtsClient(
            app_id=appid,
            api_key=api_key,
            api_secret=api_secret,
            vcn=vcn,
            aue="raw",
            auf=f"audio/L16;rate={sample_rate}",
            speed=speed,
            volume=volume,
            pitch=pitch,
            tte="UTF8",
            rdn=str(rdn),
        )

        audio_bytes = bytearray()
        for chunk in client.stream(text):
            if not isinstance(chunk, dict):
                continue

            # chunk 本身就是 data 对象，包含 audio / status / ced
            audio_b64 = chunk.get("audio")
            if audio_b64:
                audio_bytes.extend(base64.b64decode(audio_b64))

        if not audio_bytes:
            raise SynthesisError("合成成功但未收到音频数据")

        write_wav(output_path, bytes(audio_bytes), sample_rate=sample_rate)
        return output_path

    except TtsError as e:
        raise SynthesisError(f"讯飞 TTS SDK 调用失败：{e}") from e
    except SynthesisError:
        raise
    except Exception as e:
        raise SynthesisError(f"合成过程异常：{e}") from e


def get_output_path(save_dir: str) -> str:
    """根据保存目录生成带时间戳的 WAV 文件路径。"""
    from datetime import datetime
    os.makedirs(save_dir, exist_ok=True)
    timestamp = datetime.now().strftime("%Y-%m-%d_%H:%M:%S")
    return os.path.join(save_dir, f"{timestamp}.wav")
