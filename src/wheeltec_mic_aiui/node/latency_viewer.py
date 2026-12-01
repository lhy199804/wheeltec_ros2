#!/usr/bin/env python3
"""
语音交互延迟可视化节点。
订阅 /voice_latency topic，汇总并打印各环节耗时。
"""

import rclpy
from rclpy.node import Node
from wheeltec_mic_msg.msg import LatencyEvent


class LatencyViewer(Node):
    def __init__(self):
        super().__init__('latency_viewer')
        self.sub = self.create_subscription(
            LatencyEvent, 'voice_latency', self.on_event, 10)
        self.session_events = []
        self.session_start_ns = None
        self.last_event_ns = None
        self.session_id = 0
        self.get_logger().info('Latency viewer started')

    def on_event(self, msg: LatencyEvent):
        ts = msg.timestamp_ns

        # 以 wake 事件或超过 10 秒无事件作为新会话边界
        if msg.event == 'wake' or (self.last_event_ns is not None and
                                   (ts - self.last_event_ns) > 10_000_000_000):
            if self.session_events:
                self.print_session()
            self.session_id += 1
            self.session_events = []
            self.session_start_ns = ts

        self.session_events.append((msg.event, ts, msg.detail))
        self.last_event_ns = ts

        if msg.event == 'tts_start':
            self.print_session()
            self.session_events = []
            self.session_start_ns = None

    def print_session(self):
        if not self.session_events:
            return

        start = self.session_start_ns or self.session_events[0][1]
        print(f"\n========== 会话 #{self.session_id} 延迟分析 ==========")

        prev_event, prev_ts, _ = self.session_events[0]
        print(f"  {prev_event:12s} @ {self._fmt_ms(prev_ts - start):>8s} (基准)")

        for event, ts, detail in self.session_events[1:]:
            delta = ts - prev_ts
            total = ts - start
            detail_str = f" | {detail[:40]}" if detail else ""
            print(f"  {event:12s} @ {self._fmt_ms(total):>8s} (+{self._fmt_ms(delta):>8s}){detail_str}")
            prev_event, prev_ts = event, ts

        total = self.session_events[-1][1] - start
        print(f"  总耗时: {self._fmt_ms(total)}")
        print("=" * 44)

    @staticmethod
    def _fmt_ms(ns: int) -> str:
        return f"{ns / 1e6:.1f}ms"


def main(args=None):
    rclpy.init(args=args)
    node = LatencyViewer()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
