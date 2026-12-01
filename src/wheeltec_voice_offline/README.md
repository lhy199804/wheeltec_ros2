# wheeltec_voice_offline

Wheeltec 轮式机器人的离线语音前端：本地流式 ASR（sherpa-onnx） + 本地 TTS，用于替换旧工作空间中的 `wheeltec_mic_aiui` 语音节点。大模型对话仍走旧包的 `chat_service`（联网）。

TTS 同时支持两种模型，按模型目录自动识别：

- **ZipVoice**（默认）：`sherpa-onnx-zipvoice-distill-int8-zh-en-emilia`，零样本音色克隆，中英混读，句内连读更自然；模型输出 24kHz，在引擎内重采样为 16kHz 后进入原有播放链路。
- **VITS**：`sherpa-onnx-vits-zh-ll`，16kHz 多人声模型，实时性更好；作为 Orin 性能不足或资产缺失时的回退。

- 本包负责：`/awake_flag` → 本地问候 → 采集与流式识别 → 发布 `/voice_words`；订阅 `/feedback_words` 做本地 TTS 播报；`/awake_flag=0` 休眠。
- 旧包负责：话筒串口驱动 `/dev/wheeltec_mic`、LLM 对话（`chat_service`）、命令词（`command_recognition`）。
- **新旧语音节点不能同时运行**：会抢占 ALSA 设备并重复发布 `/voice_words`。在线用旧 `aiui_chat.launch.py`，离线用本包，二选一。

## 依赖

- ROS 2 Humble
- `libasound2-dev`、`alsa-utils`
- sherpa-onnx v2.0.3 预编译 shared 库（放在 `third_party/`，不入库）
- 模型（放在 `models/`，不入库）：
  - `sherpa-onnx-streaming-zipformer-zh-14M-2023-02-23`（int8 三件套，纯中文）
  - `sherpa-onnx-zipvoice-distill-int8-zh-en-emilia`（默认 TTS，约 146MB）+ `vocos_24khz.onnx`（约 52MB）+ `lexicon-en-us.txt`
  - `sherpa-onnx-vits-zh-ll`（回退 TTS，约 119MB，5 个音色，默认 1 号男声）
- 参考音频资产（随包安装，`assets/`）：`tts_reference.wav`（24kHz）与同名 `.txt`，用于 ZipVoice 音色克隆；由 `scripts/generate_greeting.sh` 与 `assets/greeting.pcm` 一并维护（见“音色说明”）。

```bash
sudo apt install libasound2-dev alsa-utils
```

## 获取第三方库与模型

```bash
bash src/wheeltec_voice_offline/scripts/fetch_third_party.sh
bash src/wheeltec_voice_offline/scripts/download_models.sh   # 约 780MB
```

下载走 `gh-proxy.com` 镜像，`curl -C -` 支持断点续传；慢网可重复执行脚本续传。脚本会跳过已就绪的部分。

## 编译

```bash
cd ~/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
source ~/Voice_Interaction_Robot/wheeltec_ros2/install/setup.bash   # 旧包（bringup 需要）
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
```

- 未设置 `SHERPA_ONNX_ROOT` 时，CMake 按架构自动选择 `third_party/sherpa-onnx/linux-x64` 或 `linux-aarch64`；也可显式导出 `SHERPA_ONNX_ROOT=/path/to/sherpa-onnx/linux-x64`。
- 安装后的可执行文件带 RPATH，直接指向 `third_party/.../lib`；把整个工作空间挪走时需同步挪动 `third_party/`。

## 运行

1. 确认声卡（部署机必须做）：

   ```bash
   arecord -l   # 找话筒 CARD/DEV
   aplay -l     # 找喇叭 CARD/DEV
   ```

   默认设备：话筒 `hw:CARD=XFMDPV0018,DEV=0`，喇叭 `plughw:CARD=Device,DEV=0`。不对就用 launch 参数覆盖。

2. 只启动离线语音节点（调试用）：

   ```bash
   ros2 launch wheeltec_voice_offline offline_voice.launch.py \
     mic_device:=hw:CARD=XFMDPV0018,DEV=0 speaker_device:=plughw:CARD=Device,DEV=0
   ```

   默认 TTS 为 ZipVoice 克隆音色。切回 VITS 或强制类型：

   ```bash
   ros2 launch wheeltec_voice_offline offline_voice.launch.py \
     tts_model_name:=sherpa-onnx-vits-zh-ll tts_model_type:=vits
   ```

   `tts_model_type` 取 `auto`（默认）/`vits`/`zipvoice`；`auto` 按模型目录内是否存在 `encoder.int8.onnx`+`decoder.int8.onnx` 判断。ZipVoice 的 vocoder 与参考音频默认取 `models_dir/vocos_24khz.onnx` 与 share `assets/tts_reference.wav`，可用 `tts_vocoder`、`tts_reference_wav` 覆盖。

3. 完整接管（话筒驱动 + 离线语音 + LLM + 命令词）：

   ```bash
   ros2 launch wheeltec_voice_offline bringup_offline.launch.py
   ```

   - `use_chat:=false` 不启动 `wheeltec_mic_aiui/chat_service`（LLM 客户端）。
   - `use_commands:=false` 不启动 `command_recognition`。
   - `ollama_ros_chat` 的服务端始终随 bringup 启动。

4. 交互流程：外部发布 `/awake_flag`（`std_msgs/Int8`，非 0 唤醒）→ 本地问候 → 说整句 → `/voice_words`（`std_msgs/String`）→ 旧 LLM 回 `/feedback_words` → 本地播报；`/awake_flag=0` 休眠。

注意：旧系统中 `command_recognition` 与 `chat_service` **同时订阅 `/voice_words`**，命令词会得到两路回复。这是旧 `mic_start.launch.py` 的既有行为，不是本包引入；不需要命令词时用 `use_commands:=false`。

## 参数

默认参数在 `config/offline_voice.yaml`，launch 会覆盖 `mic_device`、`speaker_device`、`asr_model_dir`、`tts_model_dir`、`tts_model_type`、`tts_vocoder` 与 `tts_reference_wav`。`greeting_pcm` 留空时节点自动使用 share 目录下的 `assets/greeting.pcm`。

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `mic_device` / `speaker_device` | 见上 | ALSA 设备串；`pulse`/`default` 也可 |
| `asr_model_dir` | 空（launch 覆盖） | ASR 模型目录，含 int8 onnx 与 tokens.txt |
| `tts_model_dir` | 空（launch 覆盖） | TTS 模型目录；`auto` 按目录内容识别 VITS/ZipVoice |
| `tts_model_type` | `auto` | `auto` / `vits` / `zipvoice`；显式指定可避免识别歧义 |
| `tts_speaker_id` | 1 | 仅 VITS 使用：多说话人音色编号（vits-zh-ll 为 0–4）；修改后需把 `scripts/generate_greeting.sh` 内的 `--sid` 改成相同值并重跑，再重新 build/install，否则唤醒问候语仍是旧音色 |
| `tts_num_threads` | 4 | TTS 推理线程数（ZipVoice 与 VITS 共用） |
| `tts_num_steps` | 4 | ZipVoice 流匹配步数；越大越慢，4 步已满足实时性 |
| `tts_guidance_scale` | 2.0 | ZipVoice 引导强度（CFG） |
| `tts_target_rms` | 0.2 | ZipVoice 输出响度；用于改善起音偏弱 |
| `tts_feat_scale` / `tts_t_shift` | 0.1 / 0.5 | ZipVoice 模型默认参数 |
| `tts_encoder` / `tts_decoder` / `tts_vocoder` | 空 | ZipVoice 模型路径覆盖；空则按模型目录（vocoder 还会查上级目录）解析 |
| `tts_reference_wav` | 空（launch 默认 share `assets/tts_reference.wav`） | 克隆参考音频，建议 ≤10s；24kHz/16kHz 均可 |
| `tts_reference_text` | 空 | 参考文本；空则读取参考 wav 的同名 `.txt` |
| `tts_debug` | false | 打印 sherpa-onnx 模型调试日志 |
| `rule1/2/3_*` | 0.8 / 1.6 / 20.0 | 端点检测规则（秒） |
| `capture_chunk_ms` | 100 | 采集块时长 |
| `wake_words` | 小微小微 等 | 整句仅唤醒词时丢弃 |
| `greeting_text` | 请问有什么指示。 | PCM 缺失时的 TTS 回退文本 |
| `greeting_timeout_ms` / `tts_timeout_ms` | 3000 / 30000 | 播放超时 |

## 常见问题

- **断网不再卡在问候**：问候优先播放本地预录 `assets/greeting.pcm`；缺失时回退本地 TTS；再失败直接进入聆听。全程有超时，不依赖网络。
- **模型路径为空**：节点启动即抛错退出，按日志补齐 `asr_model_dir`/`tts_model_dir`（launch 的 `models_dir` 会拼出完整路径）。
- **设备打不开**：日志出现 `cannot open capture device ...` 时，用 `arecord -l`/`aplay -l` 核对，或先用 `mic_device:=default speaker_device:=default` 验证。
- **ZipVoice 启动报参考音频/文本缺失**：确认 `assets/tts_reference.wav` 与 `.txt` 已随包安装（`colcon build` 会安装到 share 目录），或显式传 `tts_reference_wav`/`tts_reference_text`。
- **Orin 上 RTF 偏高**：先用两个 file 工具实测；TTS 可调低 `tts_num_threads`，仍不够则用 `tts_model_name:=sherpa-onnx-vits-zh-ll` 回退 VITS。
- **休眠后仍会播报确认语**：休眠确认语（如“小车休眠”）会在 IDLE 状态播报，播完保持空闲、不重新开始采集；再次唤醒才恢复聆听。
- **开发机上 bringup 报 `PackageNotFoundError: ollama-ros-chat`**：在开发机直接运行 `bringup_offline.launch.py` 时若提示 `ollama_ros_chat` 的 Python 包元数据缺失（`PackageNotFoundError: ollama-ros-chat`），需先在旧工作空间正确编译/安装该包；这是旧环境问题，不影响离线语音链路。

## 实测数据（x86 开发机）

sherpa-onnx v2.0.3，x86_64，CPU；ASR 2 线程，TTS 4 线程。

- ASR：`asr_file_test` 对 `test_wavs/0.wav`（5.612s）→ 端点分段输出，末段 `final: 那么我想说的是呢大家如果对我的研究感兴趣呢`，wall 0.110s，**RTF≈0.020**。
- TTS（VITS zh-ll，`--sid 1`）：2.561s 音频，wall 0.850s，**RTF≈0.33**（含模型加载）。
- TTS（ZipVoice，4 步/4 线程/参考音频 8.1s）：6.613s 音频，wall 3.344s，**RTF≈0.51**（含模型加载）；1.4–1.5s 的短句 wall≈1.8–1.9s（RTF≈1.2–1.4，固定开销占比高，端到端仍可接受）。Orin 待实测。
- 节点启动验证（x86 无音频设备）：默认 ZipVoice 日志 `model_type=zipvoice model_sample_rate=24000`；`tts_model_name:=sherpa-onnx-vits-zh-ll` 时 `model_type=vits model_sample_rate=16000`，均正常进入 ready。
- 节点端到端（历史记录，基于旧 bilingual 模型；Pulse `module-null-sink` 数字回环，`mic_device:=pulse`、`PULSE_SOURCE=wto_e2e.monitor`，旧 `test_wavs/0.wav`+1.2s 静音）：
  - `/awake_flag=1` → `awake -> greeting`，约 2.2s 后 `greeting played`；
  - 播放 WAV 后 `/voice_words` 收到 **`昨天是 MONDAY`**（首个整句，非空）；
  - `/feedback_words="测试播报"` → `speaking: 测试播报`；
  - `/awake_flag=0` → `sleep -> idle`；无崩溃、无 `cannot open capture device`。
  - 回环测试中随后还出现了 `琦AL`、`是星` 等零散识别（回环音频尾部/环境噪声导致），不影响首个整句的正确性。

## Orin 部署（待真机补录，不阻塞）

1. 拷贝 `third_party/sherpa-onnx/linux-aarch64` 与 `models/` 到 Orin 同名路径（或设 `SHERPA_ONNX_ROOT`）。
2. `arecord -l` / `aplay -l` 确认声卡，修改 launch 参数或 `config/offline_voice.yaml`。
3. 原生编译：

   ```bash
   source /opt/ros/humble/setup.bash
   source ~/Voice_Interaction_Robot/wheeltec_ros2/install/setup.bash
   colcon build --symlink-install --packages-select wheeltec_voice_offline
   source install/setup.bash
   ```

4. 用两个 file 工具测 RTF：

   ```bash
   ros2 run wheeltec_voice_offline asr_file_test --model-dir "$PWD/models/sherpa-onnx-streaming-zipformer-zh-14M-2023-02-23" --wav "$PWD/models/sherpa-onnx-streaming-zipformer-zh-14M-2023-02-23/test_wavs/0.wav"
   ros2 run wheeltec_voice_offline tts_file_test \
     --model-dir "$PWD/models/sherpa-onnx-zipvoice-distill-int8-zh-en-emilia" \
     --vocoder "$PWD/models/vocos_24khz.onnx" \
     --reference-wav "$PWD/install/wheeltec_voice_offline/share/wheeltec_voice_offline/assets/tts_reference.wav" \
     --num-steps 4 --num-threads 4 --text "测试播报" --output /tmp/tts_zipvoice.wav
   ros2 run wheeltec_voice_offline tts_file_test --model-dir "$PWD/models/sherpa-onnx-vits-zh-ll" --text "测试播报" --output /tmp/tts_vits.wav --sid 1
   ```

5. 切换 `bringup_offline.launch.py`（停掉在线 `aiui_chat.launch.py`）。默认 ZipVoice；性能不足时 `tts_model_name:=sherpa-onnx-vits-zh-ll tts_model_type:=vits` 回退。
6. 真机断网/联网各连续 10 次验证，记录唤醒成功率与端到端延迟：**待真机补录**（本 README 不含 Orin 实测数据）。

## 测试

```bash
colcon test --packages-select wheeltec_voice_offline
colcon test-result --verbose
```

当前 6 个测试可执行文件、40 个 gtest 用例全部通过（`colcon test` 汇总 40 项），0 failures。

## 音色说明

`assets/tts_reference.wav`（及同名 `.txt`）由旧 `tts_make_ros2` 包中的讯飞 x4_yezi 合成录音剪辑而成，仅用于本地零样本音色克隆。该音色来自商业 TTS，**仅限个人本地使用，不随仓库或公开渠道分发**；公开部署请替换为自己的参考音频并同步更新 `assets/tts_reference.txt`，再重跑 `scripts/generate_greeting.sh` 重新生成问候语。

## 参考

- 设计文档：`docs/superpowers/specs/2026-11-26-offline-voice-design.md`
- 实现计划：`docs/superpowers/plans/2026-11-26-offline-voice-implementation.md`
- sherpa-onnx：https://github.com/k2-fsa/sherpa-onnx
