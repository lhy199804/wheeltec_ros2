# -*- coding: utf-8 -*-
"""ROS2 在线语音合成节点。"""
import sys

import rclpy
from rclpy.node import Node

from tts_api.synthesizer import SynthesisError, get_output_path, synthesize_to_file


class TTSNode(Node):
    """参数驱动的单次在线语音合成节点。"""

    def __init__(self):
        super().__init__("tts_node")
        self.declare_parameter("appid", "")
        self.declare_parameter("api_key", "")
        self.declare_parameter("api_secret", "")
        self.declare_parameter("voice_name", "xiaoyan")
        self.declare_parameter("speed", 50)
        self.declare_parameter("volume", 50)
        self.declare_parameter("pitch", 50)
        self.declare_parameter("sample_rate", 16000)
        self.declare_parameter("save_dir", "audio")
        self.declare_parameter("tts_text", "")
        self.declare_parameter("source_path", "")

    def run(self) -> int:
        """执行一次合成并返回退出码。"""
        appid = self.get_parameter("appid").get_parameter_value().string_value
        api_key = self.get_parameter("api_key").get_parameter_value().string_value
        api_secret = self.get_parameter("api_secret").get_parameter_value().string_value
        voice_name = self.get_parameter("voice_name").get_parameter_value().string_value
        speed = self.get_parameter("speed").get_parameter_value().integer_value
        volume = self.get_parameter("volume").get_parameter_value().integer_value
        pitch = self.get_parameter("pitch").get_parameter_value().integer_value
        sample_rate = self.get_parameter("sample_rate").get_parameter_value().integer_value
        save_dir = self.get_parameter("save_dir").get_parameter_value().string_value
        tts_text = self.get_parameter("tts_text").get_parameter_value().string_value
        source_path = self.get_parameter("source_path").get_parameter_value().string_value

        if not tts_text.strip():
            self.get_logger().error("参数 tts_text 为空，没有需要合成的文本")
            return 1

        if not all([appid, api_key, api_secret]):
            self.get_logger().error("参数 appid、api_key、api_secret 不能为空")
            return 1

        save_dir = self._resolve_save_dir(save_dir, source_path)
        output_path = get_output_path(save_dir)

        self.get_logger().info(f"开始合成：text='{tts_text}', voice={voice_name}, "
                               f"speed={speed}, volume={volume}, pitch={pitch}")

        try:
            result_path = synthesize_to_file(
                text=tts_text,
                output_path=output_path,
                appid=appid,
                api_key=api_key,
                api_secret=api_secret,
                vcn=voice_name,
                speed=speed,
                volume=volume,
                pitch=pitch,
                sample_rate=sample_rate,
            )
            self.get_logger().info(f"合成完成：{result_path}")
            return 0
        except SynthesisError as e:
            self.get_logger().error(f"合成失败：{e}")
            return 1

    def _resolve_save_dir(self, save_dir: str, source_path: str) -> str:
        """解析音频保存目录。"""
        import os
        if save_dir.startswith("/"):
            return save_dir
        if source_path:
            return os.path.join(source_path, save_dir)
        return save_dir


def main(args=None):
    rclpy.init(args=args)
    node = TTSNode()
    try:
        exit_code = node.run()
    finally:
        node.destroy_node()
        rclpy.shutdown()
    sys.exit(exit_code)


if __name__ == "__main__":
    main()
