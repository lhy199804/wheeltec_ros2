# 讯飞在线语音合成用户手册

## 1. 功能简介

本功能包基于讯飞开放平台**在线语音合成 API**，将文本实时合成为 WAV 音频。适用于 ROS2 Humble，可在 x86 及 ARM 平台（如 Jetson Orin）上运行。

## 2. 环境要求

- ROS2 Humble（已 source `/opt/ros/humble/setup.bash`）
- Python 3.10+
- 网络连接（需访问 `wss://tts-api.xfyun.cn/v2/tts`）

## 3. 安装依赖

进入功能包目录：

```bash
cd /home/lhy/fishbot/src/tts_api_ros2
```

安装 Python 依赖：

```bash
pip install -r requirements.txt
```

核心依赖说明：

| 包名 | 用途 |
|------|------|
| `xfyunsdkspeech` | 讯飞官方语音合成 SDK |
| `rclpy` | ROS2 Python 客户端库 |
| `PyQt5` | GUI 界面 |
| `pygame` | 音频播放 |

## 4. 配置凭证

在 `config/tts_params.yaml` 中填写你的讯飞开放平台凭证：

```yaml
tts_node:
    ros__parameters:
        appid: "你的 APPID"
        api_key: "你的 APIKey"
        api_secret: "你的 APISecret"
        voice_name: "xiaoyan"
        speed: 50
        volume: 50
        pitch: 50
        sample_rate: 16000
        save_dir: "audio"
        tts_text: ""
```

> **安全提示**：`api_key` 和 `api_secret` 属于敏感信息。多人协作或提交 git 时，建议使用环境变量或命令行参数覆盖，不要直接写入仓库文件。

## 5. 编译功能包

```bash
cd /home/lhy/fishbot
source /opt/ros/humble/setup.bash
source install/setup.bash
colcon build --packages-select tts_api
```

编译成功后，重新 source：

```bash
source install/setup.bash
```

## 6. 使用方式

### 6.1 命令行启动节点（单次合成）

```bash
ros2 run tts_api tts_node --ros-args \
  --params-file /home/lhy/fishbot/src/tts_api_ros2/config/tts_params.yaml \
  -p tts_text:="你好，欢迎使用机器人"
```

运行后会在 `audio/` 目录下生成以时间命名的 WAV 文件，例如：

```
audio/2026-06-19_14:26:31.wav
```

### 6.2 使用 Launch 文件

```bash
ros2 launch tts_api tts_make.launch.py
```

Launch 文件默认合成的文本为 `你好小微`，可在 `launch/tts_make.launch.py` 中修改：

```python
# 合成语音的文本输入
tts_text = {"tts_text": "你好小微"}
```

### 6.3 使用 PyQt5 GUI

在带桌面的环境中运行：

```bash
cd /home/lhy/fishbot/src/tts_api_ros2
python3 scripts/tts_gui.py
```

操作步骤：

1. 点击 **凭证设置**，填写 APPID、APIKey、APISecret（首次使用）。
2. 在文本框输入要合成的文字。
3. 选择发音人、调整语速和音量。
4. 点击 **合成并播放**。
5. 合成完成后自动播放，音频文件保存在界面显示的音频目录中。

GUI 配置文件保存在 `scripts/tts_gui_config.json`。

## 7. 参数说明

| 参数名 | 类型 | 默认值 | 说明 |
|--------|------|--------|------|
| `appid` | string | `""` | 讯飞开放平台 APPID |
| `api_key` | string | `""` | 讯飞开放平台 APIKey |
| `api_secret` | string | `""` | 讯飞开放平台 APISecret |
| `voice_name` | string | `"xiaoyan"` | 发音人（对应 API 参数 `vcn`） |
| `speed` | int | 50 | 语速 [0, 100] |
| `volume` | int | 50 | 音量 [0, 100] |
| `pitch` | int | 50 | 音高 [0, 100] |
| `sample_rate` | int | 16000 | 采样率，仅支持 8000 或 16000 |
| `save_dir` | string | `"audio"` | 音频保存目录 |
| `tts_text` | string | `""` | 待合成文本 |
| `source_path` | string | `""` | 项目根路径，用于解析相对路径 `save_dir` |

## 8. 音频输出

- 默认输出目录：`audio/`
- 文件名格式：`YYYY-MM-DD_HH:MM:SS.wav`
- 音频格式：RIFF WAV，PCM 16bit，单声道，16000Hz

如果 `save_dir` 为绝对路径（以 `/` 开头），则直接使用；否则相对于 `source_path` 拼接。

## 9. 常见问题

### 9.1 合成失败，提示参数错误

检查 `appid`、`api_key`、`api_secret` 是否填写正确，且已在讯飞开放平台开通“在线语音合成”服务。

### 9.2 合成失败，提示文本过长

讯飞在线语音合成单次文本长度不能超过 8000 字节（约 2000 汉字）。如需更长文本，请自行分段后多次调用。

### 9.3 合成成功但无音频数据

检查 `voice_name`（发音人）是否在你的讯飞控制台已添加/授权。部分发音人需要先在控制台添加才能使用。

### 9.4 包名重复导致 colcon build 失败

如果工作空间中还存在另一个名为 `tts` 的包（如 `src/tts_make_ros2/`），请将本包保持为 `tts_api`，或移除/重命名冲突的包。

### 9.5 出现 WebSocket timeout 日志

合成完成后出现如下日志属于正常现象：

```
WebSocket error: ... reason=server read msg timeout
```

这是服务端返回音频后主动关闭连接导致的，不影响 WAV 文件生成。

### 9.6 Jetson 上安装依赖较慢或失败

部分 PyPI 包在 ARM 上可能没有预编译 wheel，需要从源码编译。可尝试：

```bash
pip install --upgrade pip
pip install -r requirements.txt --no-cache-dir
```

如遇 `PyQt5` 编译困难，可改用系统包管理器安装：

```bash
sudo apt-get install python3-pyqt5
```

## 10. 命令速查

```bash
# 编译
cd /home/lhy/fishbot
colcon build --packages-select tts_api
source install/setup.bash

# 单次合成
ros2 run tts_api tts_node --ros-args \
  --params-file src/tts_api_ros2/config/tts_params.yaml \
  -p tts_text:="你好"

# Launch 启动
ros2 launch tts_api tts_make.launch.py

# GUI
python3 /home/lhy/fishbot/src/tts_api_ros2/scripts/tts_gui.py
```
