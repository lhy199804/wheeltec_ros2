# 离线语音链路设计（wheeltec_voice_offline）

日期：2026-11-26
状态：设计已确认，待实现

## 1. 背景与目标

现有系统（`~/Voice_Interaction_Robot/wheeltec_ros2`）的语音链路依赖科大讯飞 AIUI 云端 ASR/TTS 与云端语义，断网后虽然硬件仍能唤醒，但节点会卡在等待云端问候语合成，永远不进入录音。

目标：在不修改旧项目的前提下，新建独立 ROS2 工作空间，提供一套全本地语音前端，替换 AIUI 节点；大模型对话保持联网（经旧包的 `chat_service`）。

成功标准：

- 断网状态下：硬件唤醒 → 本地问候 → 本地识别 → 本地播报，全链路可用且不会卡死。
- 联网状态下：对话问答与命令词控制行为与现有系统一致。
- 旧项目零改动，在线/离线通过切换 launch 选择。

## 2. 目标环境

| | 开发机 | 部署机 |
|---|---|---|
| 硬件 | x86_64 笔记本，16 核，无 GPU | Jetson Orin NX 8/16GB（aarch64） |
| 系统 | Ubuntu 22.04.5 | JetPack 6.x（Ubuntu 22.04） |
| ROS 2 | Humble | Humble |
| 编译 | 各平台原生 colcon 编译 | 各平台原生 colcon 编译，不做交叉编译 |
| sherpa-onnx | `third_party/sherpa-onnx/linux-x64` | `third_party/sherpa-onnx/linux-aarch64` |
| 模型 | 共用同一份 ONNX 模型 | 从开发机拷贝 |

## 3. 与现有系统的边界

旧工作空间继续提供：

- `wheeltec_mic`：麦克风阵列串口驱动，发布 `/awake_flag`、`/voice_flag`、`/awake_angle`。
- `chat_service`：订阅 `/voice_words`，调用联网 LLM，发布 `/feedback_words`。
- `command_recognition`：命令词模式，订阅 `/voice_words`，发布 `/feedback_words`。
- `ollama_ros_chat`：LLM 服务。

新节点只替换旧包中的 `wheeltec_mic_aiui` 节点。两者不能同时运行：都会独占 ALSA 设备，并同时发布 `/voice_words`。

使用方式：先 `source` 旧工作空间 `install/setup.bash`，再 `source` 新工作空间 `install/setup.bash`。

## 4. 目录结构

```
~/Voice_Interaction_Robot/wheeltec_offline_ws/
├── src/wheeltec_voice_offline/
│   ├── CMakeLists.txt
│   ├── package.xml
│   ├── include/wheeltec_voice_offline/
│   │   ├── alsa_capture.hpp
│   │   ├── alsa_playback.hpp
│   │   ├── asr_engine.hpp
│   │   ├── tts_engine.hpp
│   │   ├── greeting_player.hpp
│   │   └── offline_voice_node.hpp
│   ├── src/*.cpp
│   ├── node/offline_voice_node.cpp
│   ├── launch/offline_voice.launch.py
│   ├── config/offline_voice.yaml
│   ├── assets/greeting.pcm
│   ├── scripts/download_models.sh
│   ├── scripts/generate_greeting.sh
│   └── test/
├── models/
└── third_party/sherpa-onnx/{linux-x64,linux-aarch64}/
```

## 5. ROS 接口

| 方向 | 话题 | 类型 | 说明 |
|---|---|---|---|
| 订阅 | `/awake_flag` | std_msgs/Int8 | 1=唤醒，0=休眠 |
| 订阅 | `/voice_flag` | std_msgs/Int8 | 串口就绪标志，可选门控 |
| 订阅 | `/feedback_words` | std_msgs/String | 待播报文本 |
| 发布 | `/voice_words` | std_msgs/String | 仅发端点检测后的整句结果 |

`/voice_words` 只发布整句最终文本，与旧 AIUI 节点行为一致（旧实现只在 `ls == true` 时发布）。中间结果不发布，避免 `chat_service` 对片段重复请求 LLM。

## 6. 状态机

```
IDLE --(awake_flag=1)--> GREETING --(播放完成或超时)--> LISTENING
LISTENING --(ASR 端点/整句)--> LISTENING（继续听，continuous 模式）
LISTENING --(feedback_words)--> SPEAKING --(播报完成或超时)--> LISTENING
任意状态 --(awake_flag=0)--> IDLE
```

- IDLE：关闭采集，重置识别流。
- GREETING：播放预录 PCM，最长 3 秒。
- LISTENING：采集线程持续喂流式识别；整句非空且不含唤醒词时发布。
- SPEAKING：暂停采集（丢弃输入），本地 TTS 合成并播放；播报结束回 LISTENING。

## 7. 组件

| 组件 | 职责 | 依赖 |
|---|---|---|
| `AlsaCapture` | 打开采集设备，按 100ms 块读取 16kHz/S16LE/单声道，int16→float | ALSA |
| `AlsaPlayback` | 打开播放设备，阻塞写 PCM，处理 xrun 恢复，支持强制中止 | ALSA |
| `AsrEngine` | 封装 sherpa-onnx 流式识别器与端点规则，`AcceptWaveform` / `IsEndpoint` / `GetText` / `Reset` | sherpa-onnx |
| `TtsEngine` | 封装 sherpa-onnx 离线合成，文本→PCM | sherpa-onnx |
| `GreetingPlayer` | 读取预录 PCM 播放；文件缺失时调用 `TtsEngine` 合成；仍失败则跳过 | 上两者 |
| `OfflineVoiceNode` | 参数、话题、状态机、线程编排 | 上列 |

线程模型：

- ROS executor 线程：处理订阅回调，只做状态切换和入队。
- 采集线程：LISTENING 时读 ALSA → 送 ASR → 端点时发布；SPEAKING/IDLE 时阻塞等待。
- 播报线程：从队列取文本 → TTS 合成 → ALSA 播放。
- 状态与队列用互斥锁 + 条件变量保护。

## 8. 参数（config/offline_voice.yaml）

```yaml
offline_voice_node:
  ros__parameters:
    mic_device: "hw:CARD=XFMDPV0018,DEV=0"
    speaker_device: "plughw:CARD=Device,DEV=0"
    asr_model_dir: ""
    asr_tokens: ""
    tts_model_dir: ""
    tts_tokens: ""
    tts_lexicon: ""
    tts_dict_dir: ""
    tts_noise_scale: 0.667
    tts_noise_scale_w: 0.8
    tts_speed: 1.0
    greeting_pcm: ""
    greeting_timeout_ms: 3000
    tts_timeout_ms: 30000
    capture_chunk_ms: 100
    rule1_min_trailing_silence: 0.8
    rule2_min_trailing_silence: 1.6
    rule3_min_utterance_length: 20
    wake_words: ["小微小微", "小薇小薇", "小V小V", "小v小v", "你好小微", "你好小薇", "小星小星"]
```

- 设备名与模型路径全部参数化，launch 里按平台给默认值，不在代码中硬编码任何绝对路径。
- 模型目录为必填项：launch 会传入具体路径，为空时节点启动即报错退出。
- `greeting_pcm` 为空时由 launch 解析为包 share 目录下的 `assets/greeting.pcm`。
- 唤醒后保持持续聆听，直到 `awake_flag=0`，不提供单次对话模式。

## 9. 模型

- ASR：`sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16`（int8），流式、支持中英混合，CPU 实时余量充足。
- TTS：`vits-zh-hf-fanchen-C`（16kHz 单模型），比 Matcha+Vocoder 链路更省内存、部署更简单。若 Orin NX 上 RTF 不达标，备选 `vits-zh-aishell3` 或更小的 VITS 模型。
- 模型下载脚本从 sherpa-onnx 官方发布地址获取；访问受限时改用 ModelScope 镜像。下载后记录版本与校验信息。
- 模型存放 `wheeltec_offline_ws/models/`，不放入包内，不纳入版本控制。

## 10. 构建与部署

- 第三方库：下载与当前架构匹配的 sherpa-onnx 预编译包，解压到 `third_party/sherpa-onnx/<linux-x64|linux-aarch64>`。固定一个验证过的版本，版本号记录在 README。
- CMake：通过环境变量 `SHERPA_ONNX_ROOT` 定位头文件与库；使用 sherpa-onnx C API（`sherpa-onnx/c-api/c-api.h`）以获得稳定 ABI，链接预编译目录内全部共享库并设置 RPATH。
- 开发机与 Orin 各自原生编译：
  ```
  colcon build --symlink-install
  ```
- Orin 部署步骤（写入 README）：
  1. 安装 ROS 2 Humble 编译依赖与 alsa-utils。
  2. 拷贝 aarch64 预编译库与 `models/`。
  3. 用 `arecord -l` / `aplay -l` 确认声卡名，修改 yaml。
  4. colcon 编译，运行基准工具确认 RTF。
  5. 切换 launch 启动离线方案。

## 11. 错误处理

| 场景 | 行为 |
|---|---|
| 模型加载失败 | 启动即报错退出，日志列出缺失路径 |
| ALSA 打开失败 | 重试（最多 10 次，间隔递增），仍失败则节点退出并报错 |
| 播放 xrun | recover；失败则 prepare 后重试，连续失败则重新打开设备 |
| 问候音频缺失 | 用本地 TTS 合成问候；合成失败则跳过问候直接聆听 |
| 问候/播报超时 | 强制中止播放（`snd_pcm_drop`），记录警告，进入下一状态 |
| ASR 端点但文本为空 | 重置识别流，继续聆听 |
| 整句只含唤醒词 | 丢弃，不发布 |
| TTS 合成失败 | 记录错误，丢弃该条，恢复聆听 |

节点内部不发起任何网络请求，断网不影响语音链路。

## 12. 测试

单元测试（gtest，x86 可跑）：

- 唤醒词过滤：仅唤醒词、唤醒词+指令、无关文本三种输入。
- 状态机转换：awake/sleep、播报期间丢弃采集、超时回退。
- 问候回退顺序：文件 → 本地 TTS → 跳过（用假引擎验证）。

工具：

- `asr_file_test`：中文 WAV → 输出识别文本。
- `tts_file_test`：文本 → 输出 WAV，可与输入文本人工比对。
- `benchmark`：测量 ASR/TTS 的 RTF 与整句延迟，x86 与 Orin 各跑一遍并记录。

真机验证（Orin）：

- 断网：唤醒 → 问候 → 命令词控制 → 对话；确认播报期间不自听。
- 联网：对话问答正常。
- 各场景连续 10 次，记录识别成功率与端到端延迟。

## 13. 明确不做（v1）

- 不修改旧项目任何文件。
- 不改变唤醒方案（仍由硬件降噪板检测）。
- 不做本地 LLM，大模型仍走 `chat_service` 联网。
- 不做全双工回声消除/降噪（依赖麦克风阵列硬件前端）。
- 不做 GPU/CUDA 加速，预留后续接入空间。
- 不做延迟监控事件发布。

## 14. 风险

| 风险 | 缓解 |
|---|---|
| Orin NX 上 TTS RTF 偏高 | 基准测试；换更小模型 |
| 官方预编译库在 JetPack 6 上的兼容性 | 优先实测；必要时在 Orin 上源码编译 sherpa-onnx |
| 开发机无麦克风阵列 | 用 WAV 与普通麦克风验证功能，实时性/稳定性在 Orin 实测 |
| 模型下载源访问受限 | 改用 ModelScope 镜像 |
| 新旧节点误同时启动 | launch 与 README 明确二选一；运行前检查话题发布者 |
