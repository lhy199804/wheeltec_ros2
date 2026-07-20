#!/bin/bash

# 固定目标设备（根据你的 pactl list 输出）
SINK_NAME="alsa_output.usb-C-Media_Electronics_Inc._USB_Audio_Device-00.analog-stereo"

# 要播放的 WAV 文件（可以修改为你的路径）
WAV_FILE="/home/htsn/Voice_Interaction_Robot/wheeltec_ros2/src/tts_make_ros2/audio/online_yanshi.wav"

# 1. 切换默认声卡
echo "切换到 USB 声卡: $SINK_NAME"
pactl set-default-sink "$SINK_NAME"

# 2. （可选）将所有正在播放的音频流也迁移到新声卡
for id in $(pactl list short sink-inputs | awk '{print $1}'); do
    echo "移动音频流 $id 到 USB 声卡"
    pactl move-sink-input "$id" "$SINK_NAME"
done

# 3. 播放 WAV 文件
if [ ! -f "$WAV_FILE" ]; then
    echo "错误: 文件不存在 - $WAV_FILE"
    exit 1
fi

echo "播放文件: $WAV_FILE"
# 使用 paplay（PulseAudio 原生）或 aplay（ALSA 后备）
if command -v paplay &> /dev/null; then
    paplay "$WAV_FILE"
elif command -v aplay &> /dev/null; then
    aplay "$WAV_FILE"
else
    echo "错误: 找不到 paplay 或 aplay，请安装 alsa-utils 或 pulseaudio-utils"
    exit 1
fi

echo "播放完成"
