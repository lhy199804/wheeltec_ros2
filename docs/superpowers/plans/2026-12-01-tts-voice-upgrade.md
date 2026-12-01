# TTS 音色升级（vits-zh-ll 1 号男声）Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把默认离线 TTS 从 `vits-zh-hf-fanchen-C` 切换为 `sherpa-onnx-vits-zh-ll` 的 1 号男声，16kHz 音频链路保持不变。

**Architecture:** `TtsEngine` 增加 speaker id 并透传给 `SherpaOnnxGenerationConfig.sid`；节点通过新参数 `tts_speaker_id`（默认 1）配置；下载脚本、launch、问候语资产与 README 同步更新。状态机、播放、采集均不改。

**Tech Stack:** ROS2 Humble、C++17、sherpa-onnx v2.0.3 C API、ament_cmake/gtest、bash 下载脚本。

**Spec:** `docs/superpowers/specs/2026-12-01-tts-voice-upgrade-design.md`

---

## File Structure

| 文件 | 责任 |
|------|------|
| `scripts/download_models.sh` | 下载/解压 ASR 与 TTS 模型；TTS 目标改为 zh-ll |
| `include/wheeltec_voice_offline/tts_engine.hpp` | Options 增加 `speaker_id`，保存为成员 |
| `src/tts_engine.cpp` | 合成时设置 `config.sid` |
| `tools/tts_file_test.cpp` | 新增 `--sid N` |
| `src/offline_voice_node.cpp` | 新参数 `tts_speaker_id` 与校验 |
| `config/offline_voice.yaml` | 默认 `tts_speaker_id: 1` |
| `launch/offline_voice.launch.py` | 默认 TTS 模型目录改为 zh-ll |
| `scripts/generate_greeting.sh` | 用新模型 + sid 1 生成问候语 |
| `assets/greeting.pcm` | 重新生成的 16kHz 问候语 |
| `README.md` | 模型、参数、RTF 说明 |

所有命令默认在 `/home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws` 执行，并先执行：

```bash
source /opt/ros/humble/setup.bash
source install/setup.bash
```

---

### Task 1: 下载脚本切换到 vits-zh-ll 并获取模型

**Files:**
- Modify: `src/wheeltec_voice_offline/scripts/download_models.sh:12-13,25-28`

- [ ] **Step 1: 修改模型常量与就绪检查**

把：

```bash
TTS_DIR="vits-zh-hf-fanchen-C"
```

改为：

```bash
TTS_DIR="sherpa-onnx-vits-zh-ll"
```

把 `tts_ready()`：

```bash
tts_ready() {
  local d="$MODELS/$TTS_DIR"
  [ -f "$d/vits-zh-hf-fanchen-C.onnx" ] && [ -f "$d/tokens.txt" ] && [ -f "$d/lexicon.txt" ]
}
```

改为：

```bash
tts_ready() {
  local d="$MODELS/$TTS_DIR"
  [ -f "$d/model.onnx" ] && [ -f "$d/tokens.txt" ] && [ -f "$d/lexicon.txt" ]
}
```

- [ ] **Step 2: 运行下载脚本**

Run:

```bash
bash src/wheeltec_voice_offline/scripts/download_models.sh
```

Expected: 下载约 119MB（gh-proxy，约 450KB/s），最后输出 `models ready:` 并列出两个模型目录。若中断可重复执行（脚本带 `-C -` 续传）。

- [ ] **Step 3: 验证模型文件**

Run:

```bash
ls -l models/sherpa-onnx-vits-zh-ll/model.onnx models/sherpa-onnx-vits-zh-ll/tokens.txt models/sherpa-onnx-vits-zh-ll/lexicon.txt
```

Expected: `model.onnx` 约 121MB，另外两个文件存在且非空。

- [ ] **Step 4: 提交**

```bash
git add src/wheeltec_voice_offline/scripts/download_models.sh
git commit -m "chore: TTS 模型下载切换为 sherpa-onnx-vits-zh-ll"
```

---

### Task 2: TtsEngine 与 tts_file_test 支持 speaker id

**Files:**
- Modify: `src/wheeltec_voice_offline/include/wheeltec_voice_offline/tts_engine.hpp:14-24,37-40`
- Modify: `src/wheeltec_voice_offline/src/tts_engine.cpp:44-48,140-143`
- Modify: `src/wheeltec_voice_offline/tools/tts_file_test.cpp:15-19,28-70,77-110`

- [ ] **Step 1: 先演示失败（CLI 集成测试）**

Run:

```bash
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$PWD/models/sherpa-onnx-vits-zh-ll" \
  --text "测试播报" --output /tmp/sid_test.wav --sid 1
```

Expected: `unknown argument: --sid`，退出码 2。

- [ ] **Step 2: 修改 TtsEngine 头文件**

在 `Options` 的 `int num_threads{2};` 后增加：

```cpp
    int speaker_id{0};     // multi-speaker models: 0-based speaker id
```

在私有成员 `int sample_rate_{0};` 后增加：

```cpp
  int speaker_id_{0};
```

- [ ] **Step 3: 修改 TtsEngine 实现**

在 `TtsEngine::TtsEngine` 顶部（`if (options.model_dir.empty() && options.model.empty())` 之前）增加：

```cpp
  speaker_id_ = options.speaker_id;
```

在 `Synthesize()` 的 `config.silence_scale = 0.2f;` 后增加：

```cpp
  config.sid = speaker_id_;
```

- [ ] **Step 4: 修改 tts_file_test**

用法字符串改为：

```cpp
               "usage: tts_file_test --model-dir DIR --text TEXT --output out.wav "
               "[--raw out.pcm] [--speed 1.0] [--sid N] [--num-threads N]\n");
```

变量声明在 `int num_threads = 2;` 后增加：

```cpp
  int sid = 0;
```

参数解析在 `--num-threads` 分支前增加：

```cpp
    } else if (std::strcmp(argv[i], "--sid") == 0 && i + 1 < argc) {
      char * end = nullptr;
      const long value = std::strtol(argv[++i], &end, 10);
      if (end == argv[i] || *end != '\0' || value < 0 || value > 10000) {
        std::fprintf(stderr, "invalid --sid: %s\n", argv[i]);
        Usage();
        return 2;
      }
      sid = static_cast<int>(value);
```

在 `options.num_threads = num_threads;` 后增加：

```cpp
  options.speaker_id = sid;
```

- [ ] **Step 5: 构建**

Run:

```bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
```

Expected: `Finished <<< wheeltec_voice_offline`，无 warning。

- [ ] **Step 6: 验证 sid 透传**

Run:

```bash
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$PWD/models/sherpa-onnx-vits-zh-ll" \
  --text "测试播报" --output /tmp/sid0.wav --sid 0
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$PWD/models/sherpa-onnx-vits-zh-ll" \
  --text "测试播报" --output /tmp/sid1.wav --sid 1
cmp -s /tmp/sid0.wav /tmp/sid1.wav && echo "SAME (BAD)" || echo "DIFFERENT (expected)"
python3 - <<'EOF'
import wave
for f in ('/tmp/sid0.wav', '/tmp/sid1.wav'):
    w = wave.open(f)
    print(f, w.getframerate(), w.getnchannels())
EOF
```

Expected: `DIFFERENT (expected)`；两个文件均为 `16000 1`。可选：`paplay /tmp/sid1.wav` 确认是 1 号男声。

- [ ] **Step 7: 运行测试**

Run:

```bash
colcon test --packages-select wheeltec_voice_offline --event-handlers console_direct+
colcon test-result --verbose
```

Expected: `31 tests, 0 errors, 0 failures, 0 skipped`。

- [ ] **Step 8: 提交**

```bash
git add src/wheeltec_voice_offline/include/wheeltec_voice_offline/tts_engine.hpp \
        src/wheeltec_voice_offline/src/tts_engine.cpp \
        src/wheeltec_voice_offline/tools/tts_file_test.cpp
git commit -m "feat: TTS 支持 speaker id（--sid / Options.speaker_id）"
```

---

### Task 3: 节点参数 tts_speaker_id 与默认配置

**Files:**
- Modify: `src/wheeltec_voice_offline/src/offline_voice_node.cpp:92-102,125-131`
- Modify: `src/wheeltec_voice_offline/config/offline_voice.yaml:13-14`

- [ ] **Step 1: 声明参数**

在 `tts_options_.num_threads = declare_parameter<int>("tts_num_threads", 2);` 后增加：

```cpp
  tts_options_.speaker_id = declare_parameter<int>("tts_speaker_id", 1);
```

在 TTS 模型目录校验（`if (!std::filesystem::is_directory(tts_options_.model_dir)) ...`）之后增加：

```cpp
  if (tts_options_.speaker_id < 0) {
    throw std::runtime_error("tts_speaker_id must be non-negative");
  }
```

- [ ] **Step 2: 更新 YAML 默认值**

在 `config/offline_voice.yaml` 的 `tts_num_threads: 2` 后增加：

```yaml
    tts_speaker_id: 1
```

- [ ] **Step 3: 构建**

Run:

```bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
```

Expected: 构建成功，无 warning。

- [ ] **Step 4: 验证参数校验**

Run:

```bash
timeout 20 ros2 run wheeltec_voice_offline offline_voice_node --ros-args \
  -p asr_model_dir:="$PWD/models/sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16" \
  -p tts_model_dir:="$PWD/models/sherpa-onnx-vits-zh-ll" \
  -p tts_speaker_id:=-1 2>&1 | tail -5
```

Expected: 输出包含 `tts_speaker_id must be non-negative`，进程非零退出（校验发生在打开声卡之前，不会占用设备）。

- [ ] **Step 5: 提交**

```bash
git add src/wheeltec_voice_offline/src/offline_voice_node.cpp \
        src/wheeltec_voice_offline/config/offline_voice.yaml
git commit -m "feat: 节点新增 tts_speaker_id 参数（默认 1 号音色）"
```

---

### Task 4: launch、问候语脚本与 greeting.pcm

**Files:**
- Modify: `src/wheeltec_voice_offline/launch/offline_voice.launch.py:35`
- Modify: `src/wheeltec_voice_offline/scripts/generate_greeting.sh:16-20`
- Modify (regenerate): `src/wheeltec_voice_offline/assets/greeting.pcm`

- [ ] **Step 1: 修改 launch 默认模型目录**

把：

```python
                    'tts_model_dir': [LaunchConfiguration('models_dir'), '/vits-zh-hf-fanchen-C'],
```

改为：

```python
                    'tts_model_dir': [LaunchConfiguration('models_dir'), '/sherpa-onnx-vits-zh-ll'],
```

- [ ] **Step 2: 修改问候语生成脚本**

把：

```bash
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/vits-zh-hf-fanchen-C" \
  --text "请问有什么指示。" \
  --output "$WAV" \
  --raw "$RAW"
```

改为：

```bash
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/sherpa-onnx-vits-zh-ll" \
  --text "请问有什么指示。" \
  --output "$WAV" \
  --sid 1 \
  --raw "$RAW"
```

- [ ] **Step 3: 重新生成问候语**

Run:

```bash
bash src/wheeltec_voice_offline/scripts/generate_greeting.sh
```

Expected: 输出 `samples ... sample_rate 16000 ...` 与 `wrote .../assets/greeting.pcm`。

- [ ] **Step 4: 验证资产**

Run:

```bash
ls -l src/wheeltec_voice_offline/assets/greeting.pcm
python3 -c "
d=open('src/wheeltec_voice_offline/assets/greeting.pcm','rb').read()
print('bytes',len(d),'duration_s',len(d)/2/16000)"
paplay src/wheeltec_voice_offline/assets/greeting.pcm
```

Expected: 文件非空（约 2–3 秒），时长在 1.5–4s 之间，播放为新男声“请问有什么指示。”

- [ ] **Step 5: 提交**

```bash
git add src/wheeltec_voice_offline/launch/offline_voice.launch.py \
        src/wheeltec_voice_offline/scripts/generate_greeting.sh \
        src/wheeltec_voice_offline/assets/greeting.pcm
git commit -m "feat: 问候语改用 zh-ll 1 号音色并重新生成资产"
```

---

### Task 5: README 更新与端到端验证

**Files:**
- Modify: `src/wheeltec_voice_offline/README.md:14-16,80-90,102-106,126-131`

- [ ] **Step 1: 更新模型列表**

把：

```markdown
  - `vits-zh-hf-fanchen-C`
```

改为：

```markdown
  - `sherpa-onnx-vits-zh-ll`（5 个音色，默认 1 号男声）
```

- [ ] **Step 2: 更新参数表**

在参数表 `tts_num_threads` 行后增加：

```markdown
| `tts_speaker_id` | 1 | 多说话人模型的音色编号（vits-zh-ll 为 0–4） |
```

- [ ] **Step 3: 更新 RTF 记录**

把 TTS 实测行：

```markdown
- TTS：`tts_file_test`（文本“测试播报”）→ 1.196s 音频，wall 0.456s，**RTF≈0.38**。
```

改为：

```markdown
- TTS：`tts_file_test --sid 1`（文本“测试播报”）→ 0.827s 音频，wall 0.376s，**RTF≈0.45**（x86，2 线程，含模型加载；Orin 待实测）。
```

- [ ] **Step 4: 更新示例命令**

把：

```bash
   ros2 run wheeltec_voice_offline tts_file_test --model-dir "$PWD/models/vits-zh-hf-fanchen-C" --text "测试播报" --output /tmp/tts_e2e.wav
```

改为：

```bash
   ros2 run wheeltec_voice_offline tts_file_test --model-dir "$PWD/models/sherpa-onnx-vits-zh-ll" --text "测试播报" --output /tmp/tts_e2e.wav --sid 1
```

- [ ] **Step 5: 端到端验证（笔记本声卡）**

终端 A：

```bash
ros2 run wheeltec_voice_offline offline_voice_node --ros-args \
  -p mic_device:=pulse \
  -p speaker_device:=pulse \
  -p asr_model_dir:="$PWD/models/sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16" \
  -p tts_model_dir:="$PWD/models/sherpa-onnx-vits-zh-ll"
```

Expected: 启动日志 `capture opened pulse at 16000 Hz` 与 `offline voice ready`。

终端 B：

```bash
ros2 topic pub -1 /feedback_words std_msgs/msg/String "{data: '音色升级测试'}"
```

Expected: 终端 A 出现 `speaking (idle, no listening): 音色升级测试`，默认输出设备播放新男声，无 `synthesis failed`。然后 Ctrl-C 退出，确认无残留线程/进程。

- [ ] **Step 6: 全量测试与工作区检查**

Run:

```bash
colcon test --packages-select wheeltec_voice_offline --event-handlers console_direct+
colcon test-result --verbose
git status --short
```

Expected: `31 tests, 0 errors, 0 failures, 0 skipped`；`git status` 无未跟踪构建产物（`models/`、`build/`、`install/`、`log/` 已被 gitignore）。

- [ ] **Step 7: 提交**

```bash
git add src/wheeltec_voice_offline/README.md
git commit -m "docs: 更新 TTS 模型、音色参数与 RTF 说明"
```

---

## Self-Review

- **Spec coverage：** 引擎 sid（Task 2）、节点参数（Task 3）、工具（Task 2）、YAML（Task 3）、launch（Task 4）、下载脚本（Task 1）、问候语（Task 4）、README（Task 5）、验证（各任务 + Task 5）——全部覆盖。
- **Placeholder scan：** 无 TBD/TODO；所有代码块为最终内容。
- **Type consistency：** `Options::speaker_id`（int）、`speaker_id_`（int）、`SherpaOnnxGenerationConfig.sid`（int32_t，隐式转换安全）、CLI `--sid`、节点参数 `tts_speaker_id` 命名一致。
