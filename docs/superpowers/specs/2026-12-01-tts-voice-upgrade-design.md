# TTS 音色升级设计（vits-zh-ll 1 号男声）

日期：2026-12-01
分支：feature/tts-voice-upgrade
状态：已获用户确认（方案 A：最小替换）

## 背景

当前离线 TTS 使用 `vits-zh-hf-fanchen-C`，用户试听同句合成后认为音质一般。经本机实际合成对比
（同一句“你好，我是轮式服务机器人。请问有什么可以帮您？”）试听了 5 个模型的共 10 段音频：

- 当前模型 `vits-zh-hf-fanchen-C`（16kHz）
- `sherpa-onnx-vits-zh-ll` 1–4 号音色（16kHz，5 说话人）
- `vits-melo-tts-zh_en`（44.1kHz）
- `matcha-icefall-zh-baker` + `vocos-22khz-univ`（22.05kHz）
- `kokoro-int8-multi-lang-v1_1` 中文 3/10/28 号女声、100/103 号男声（24kHz）

用户选定 `sherpa-onnx-vits-zh-ll` 的 1 号男声：整体自然、16kHz 原生输出，不需要改音频管线。

x86 开发机实测（含模型加载，2 线程 wall 1.62s / 4 线程 wall 1.22s，合成音频 3.28s）：
RTF 约 0.49（2 线程）、0.37（4 线程）。Orin NX 上待实测。

## 方案

最小替换：默认模型换为 `sherpa-onnx-vits-zh-ll`，通过新增参数 `tts_speaker_id` 选择音色，
默认 1。16kHz 单声道、状态机、半双工打断、IDLE 播报语义、ASR 全部不变。

被否方案：
- 双模型并存可切换：额外 170MB 与配置分支，当前无收益。
- 泛化支持 Matcha/Kokoro 等模型类型：需改引擎装配、词典、采样率与下载脚本，回归面大。

## 改动明细

### 1. `TtsEngine`（include/tts_engine.hpp、src/tts_engine.cpp）

- `Options` 增加 `int speaker_id{0};`
- 构造时把 `options.speaker_id` 存入私有成员 `speaker_id_`；
  `Synthesize()` 中设置 `SherpaOnnxGenerationConfig.sid = speaker_id_`。
- 采样率仍强制 16kHz，其他行为不变。

### 2. ROS 节点（offline_voice_node.cpp/.hpp）

- 新增参数 `tts_speaker_id`，默认 `1`；校验 `>= 0`，否则抛错退出（与现有参数校验风格一致）。
- 写入 `tts_options_.speaker_id`。

### 3. `tools/tts_file_test.cpp`

- 新增 `--sid N` 参数（默认 0，与 sherpa-onnx 命令行一致）；解析非法值时报错退出 2。
- 用法说明同步更新。

### 4. 配置与 launch

- `config/offline_voice.yaml` 增加 `tts_speaker_id: 1`。
- `launch/offline_voice.launch.py` 的 `tts_model_dir` 默认值改为
  `<models_dir>/sherpa-onnx-vits-zh-ll`；`tts_speaker_id` 由 `config/offline_voice.yaml` 提供。

### 5. 模型下载脚本（scripts/download_models.sh）

- `TTS_DIR="sherpa-onnx-vits-zh-ll"`，`TTS_TAR="$TTS_DIR.tar.bz2"`，仍从
  `tts-models` release 下载。
- `tts_ready()` 检查 `model.onnx`、`tokens.txt`、`lexicon.txt`。
- 解压命令保持整包解压。

### 6. 问候语资产（scripts/generate_greeting.sh、assets/greeting.pcm）

- 模型路径改为 `models/sherpa-onnx-vits-zh-ll`，调用 `tts_file_test ... --sid 1`。
- 重新生成 `assets/greeting.pcm`（16kHz 单声道 S16）并提交，唤醒问候与新音色一致。
- 问候文本保持“请问有什么指示。”（与旧系统一致）。

### 7. README

- 模型名、体积（119MB）、音色（1 号男声，共 5 个可选）更新。
- 记录 x86 RTF 实测与 Orin 待测说明。
- 下载脚本用法不变。

## 兼容性

- 旧模型目录 `models/vits-zh-hf-fanchen-C` 保留在本地但不被引用；`models/` 不入库。
- 节点参数新增，旧启动参数文件缺少该参数时使用默认 1，不破坏既有配置。
- 模型为 16kHz，`AlsaPlayback`、`GreetingPlayer`、`capture_chunk_ms` 等音频参数无需调整。

## 验证

1. `colcon build --symlink-install --packages-select wheeltec_voice_offline` 无 `-Wall -Wextra` 警告。
2. `colcon test` 31 项全部通过。
3. `ros2 run wheeltec_voice_offline tts_file_test --sid 1 ...` 输出 `sample_rate 16000`，听感与试听样本一致。
4. 重新生成 `greeting.pcm` 后 `paplay` 试听，确认是新音色。
5. 端到端：启动 `offline_voice_node`（笔记本声卡参数），发布 `/feedback_words` 播报为新音色；
   手动 `/awake_flag` 触发唤醒问候与识别链路正常。
6. Orin NX 部署后实测 RTF 并补录 README（本次不阻塞）。

## 风险

- 模型下载 119MB，需通过 gh-proxy 重新下载；失败可重试或从开发机拷贝 `models/`。
- 改动涉及引擎、节点、工具、配置、launch、脚本、README 与 1 个二进制资产，按任务拆分为小提交逐项验证。
