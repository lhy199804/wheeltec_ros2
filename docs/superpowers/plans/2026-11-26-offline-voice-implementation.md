# wheeltec_voice_offline 实现计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 新建 C++ ROS2 包 `wheeltec_voice_offline`，用 sherpa-onnx 在本地完成流式 ASR 与 TTS，替换旧 `wheeltec_mic_aiui` 节点，断网时唤醒后能本地问候、识别、播报。

**Architecture:** 一个 ament_cmake 包，核心为无 ROS 依赖的纯逻辑库（状态机、文本过滤、问候三级回退、ALSA 封装、sherpa-onnx 封装的 ASR/TTS 引擎），外加一个 rclcpp 节点负责话题与线程编排。采集线程负责 ALSA→ASR→发布，播报线程负责 TTS→ALSA，半双工互斥；所有超时可控。旧工作空间继续提供麦克风串口驱动、`chat_service`（LLM）与 `command_recognition`。

**Tech Stack:** ROS2 Humble (rclcpp, ament_cmake, ament_cmake_gtest), ALSA (libasound2), sherpa-onnx v2.0.3 C API (预编译 shared 库), gtest, Python launch。

---

## 文件结构

```
wheeltec_offline_ws/                       # git 仓库根（已存在，含 docs/）
├── .gitignore                             # build/ install/ log/ models/ third_party/
├── src/wheeltec_voice_offline/
│   ├── CMakeLists.txt
│   ├── package.xml
│   ├── README.md
│   ├── config/offline_voice.yaml
│   ├── launch/offline_voice.launch.py
│   ├── launch/bringup_offline.launch.py
│   ├── assets/greeting.pcm                # 16kHz/mono/S16LE raw，由 tts_file_test 生成
│   ├── scripts/fetch_third_party.sh
│   ├── scripts/download_models.sh
│   ├── scripts/generate_greeting.sh
│   ├── include/wheeltec_voice_offline/
│   │   ├── audio_util.hpp
│   │   ├── utterance_filter.hpp
│   │   ├── voice_state_machine.hpp
│   │   ├── audio_io.hpp                   # AudioSink / SpeechSynth 抽象
│   │   ├── greeting_player.hpp
│   │   ├── alsa_capture.hpp
│   │   ├── alsa_playback.hpp
│   │   ├── asr_engine.hpp
│   │   ├── tts_engine.hpp
│   │   └── offline_voice_node.hpp
│   ├── src/
│   │   ├── audio_util.cpp
│   │   ├── utterance_filter.cpp
│   │   ├── voice_state_machine.cpp
│   │   ├── greeting_player.cpp
│   │   ├── alsa_capture.cpp
│   │   ├── alsa_playback.cpp
│   │   ├── asr_engine.cpp
│   │   ├── tts_engine.cpp
│   │   └── offline_voice_node.cpp
│   ├── node/offline_voice_node.cpp        # main()
│   ├── tools/asr_file_test.cpp
│   ├── tools/tts_file_test.cpp
│   └── test/
│       ├── test_audio_util.cpp
│       ├── test_utterance_filter.cpp
│       ├── test_voice_state_machine.cpp
│       └── test_greeting_player.cpp
├── models/                                # 不纳入版本控制
└── third_party/sherpa-onnx/{linux-x64,linux-aarch64}/
```

职责边界：

- `audio_util` / `utterance_filter` / `voice_state_machine` / `greeting_player`：纯逻辑，不依赖 ROS、ALSA、sherpa，全部可单测。
- `alsa_capture` / `alsa_playback`：唯一直接操作 ALSA 的代码。
- `asr_engine` / `tts_engine`：唯一直接调用 sherpa-onnx 的代码。
- `offline_voice_node`：唯一依赖 ROS 的代码，只做参数、话题、线程编排。

## 参考事实（已核验）

- sherpa-onnx 最新 release：`v2.0.3`。预编译库资产名：
  - x86_64：`sherpa-onnx-v2.0.3-linux-x64-shared.tar.bz2`（29,936,514 B）
  - aarch64：`sherpa-onnx-v2.0.3-linux-aarch64-shared.tar.bz2`（29,516,176 B）
- ASR 模型包：`sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16.tar.bz2`（458,187,351 B），包内文件为 `encoder-epoch-99-avg-1.int8.onnx`、`decoder-epoch-99-avg-1.int8.onnx`、`joiner-epoch-99-avg-1.int8.onnx`、`tokens.txt`、`test_wavs/`。
- TTS 模型包：`vits-zh-hf-fanchen-C.tar.bz2`（119,326,431 B），包内为 `model.onnx`、`tokens.txt`、`lexicon.txt`、`dict/`、`*.fst`。
- 下载镜像：GitHub 资产走 `https://gh-proxy.com/` 前缀；慢网下全部用 `curl -C -` 断点续传。`raw.githubusercontent.com` 在本机可直连（已验证 v2.0.3 的 `c-api.h` 返回 200），用于在预编译包不含头文件时补 `c-api.h`。
- 旧包事实（不要再新造包名）：
  - 麦克风串口驱动是同包可执行文件：`package=wheeltec_mic_aiui, executable=wheeltec_mic`，发布 `/awake_flag`、`/voice_flag`、`/awake_angle`。
  - LLM 对话节点：`package=wheeltec_mic_aiui, executable=chat_service`（C++，节点名 `chat_node`），它是 `ollama_ros_msgs/srv/Chat` 服务 `chat_service` 的客户端，订阅 `/voice_words`，发布 `/feedback_words`。
  - 服务端：`ollama_ros_chat` 包的 launch（Python 节点 `chat_service`）。
  - 命令词：`package=wheeltec_mic_aiui, executable=command_recognition`，订阅 `/voice_words`，发布 `/feedback_words`。
  - `wheeltec_mic_aiui` 的 AIUI 可执行文件就是本包要替换的节点，**绝不能与新节点同时运行**。

---

## Task 1: 工作空间骨架、第三方库与模型获取、stub 编译

**Files:**
- Create: `.gitignore`
- Create: `src/wheeltec_voice_offline/package.xml`
- Create: `src/wheeltec_voice_offline/CMakeLists.txt`（本任务为临时最小版，Task 2 替换）
- Create: `src/wheeltec_voice_offline/node/offline_voice_node.cpp`（stub）
- Create: `src/wheeltec_voice_offline/scripts/fetch_third_party.sh`
- Create: `src/wheeltec_voice_offline/scripts/download_models.sh`
- Create: `src/wheeltec_voice_offline/config/offline_voice.yaml`
- Create: `src/wheeltec_voice_offline/launch/offline_voice.launch.py`（本任务先放占位 launch，Task 7 完善）

- [ ] **Step 1: 写 `.gitignore`**

```gitignore
build/
install/
log/
models/
third_party/
```

- [ ] **Step 2: 写 `package.xml`**

```xml
<?xml version="1.0"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd" schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>wheeltec_voice_offline</name>
  <version>0.1.0</version>
  <description>Offline voice front-end (sherpa-onnx ASR/TTS) for Wheeltec robot.</description>
  <maintainer email="lhy@example.com">lhy</maintainer>
  <license>Apache-2.0</license>

  <buildtool_depend>ament_cmake</buildtool_depend>

  <depend>rclcpp</depend>
  <depend>std_msgs</depend>
  <depend>ament_index_cpp</depend>

  <test_depend>ament_cmake_gtest</test_depend>

  <export>
    <build_type>ament_cmake</build_type>
  </export>
</package>
```

- [ ] **Step 3: 写临时最小 `CMakeLists.txt`（只验证工具链与 rclcpp）**

```cmake
cmake_minimum_required(VERSION 3.16)
project(wheeltec_voice_offline)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)

add_executable(offline_voice_node node/offline_voice_node.cpp)
target_link_libraries(offline_voice_node rclcpp::rclcpp)

install(TARGETS offline_voice_node DESTINATION lib/${PROJECT_NAME})
ament_package()
```

- [ ] **Step 4: 写 stub 节点 `node/offline_voice_node.cpp`**

```cpp
#include <rclcpp/rclcpp.hpp>

int main(int argc, char ** argv) {
  rclcpp::init(argc, argv);
  auto node = rclcpp::Node::make_shared("offline_voice_node");
  RCLCPP_INFO(node->get_logger(), "wheeltec_voice_offline stub started");
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
```

- [ ] **Step 5: 写 `scripts/fetch_third_party.sh`**

```bash
#!/usr/bin/env bash
set -euo pipefail

VERSION="${SHERPA_ONNX_VERSION:-v2.0.3}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ROOT="$(cd "$ROOT/.." && pwd)"   # workspace root

case "$(uname -m)" in
  x86_64)          ARCH="linux-x64" ;;
  aarch64|arm64)   ARCH="linux-aarch64" ;;
  *) echo "unsupported architecture: $(uname -m)"; exit 1 ;;
esac

DEST="$ROOT/third_party/sherpa-onnx/$ARCH"
if [ -f "$DEST/include/sherpa-onnx/c-api/c-api.h" ]; then
  echo "sherpa-onnx already present: $DEST"
  exit 0
fi

NAME="sherpa-onnx-${VERSION}-${ARCH}-shared.tar.bz2"
URL="https://gh-proxy.com/https://github.com/k2-fsa/sherpa-onnx/releases/download/${VERSION}/${NAME}"
mkdir -p "$ROOT/third_party/downloads" "$DEST"
TAR="$ROOT/third_party/downloads/$NAME"

echo "downloading $URL"
curl -L -C - --retry 50 --retry-all-errors --retry-delay 5 -o "$TAR" "$URL"
tar -xjf "$TAR" -C "$DEST" --strip-components=1

# Some release tarballs ship bin/lib only; fetch the matching C API header if missing.
if [ ! -f "$DEST/include/sherpa-onnx/c-api/c-api.h" ]; then
  mkdir -p "$DEST/include/sherpa-onnx/c-api"
  curl -L --retry 20 --retry-all-errors -o "$DEST/include/sherpa-onnx/c-api/c-api.h" \
    "https://raw.githubusercontent.com/k2-fsa/sherpa-onnx/${VERSION}/sherpa-onnx/c-api/c-api.h"
fi
test -f "$DEST/include/sherpa-onnx/c-api/c-api.h"
echo "installed sherpa-onnx ${VERSION} into $DEST"
```

说明：`ROOT` 先定位到包目录上一级（`src`），再上一级即工作空间根。

- [ ] **Step 6: 写 `scripts/download_models.sh`**

```bash
#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ROOT="$(cd "$ROOT/.." && pwd)"
MODELS="$ROOT/models"
DL="$MODELS/downloads"
BASE="https://gh-proxy.com/https://github.com/k2-fsa/sherpa-onnx/releases/download"

ASR_DIR="sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16"
ASR_TAR="$ASR_DIR.tar.bz2"
TTS_DIR="vits-zh-hf-fanchen-C"
TTS_TAR="$TTS_DIR.tar.bz2"

mkdir -p "$DL"

fetch() {
  local url="$1" out="$2"
  echo "fetching $url"
  curl -L -C - --retry 50 --retry-all-errors --retry-delay 10 -o "$out" "$url"
}

if [ ! -f "$MODELS/$ASR_DIR/encoder-epoch-99-avg-1.int8.onnx" ]; then
  fetch "$BASE/asr-models/$ASR_TAR" "$DL/$ASR_TAR"
  tar -xjf "$DL/$ASR_TAR" -C "$MODELS" --wildcards \
    "*/encoder-epoch-99-avg-1.int8.onnx" \
    "*/decoder-epoch-99-avg-1.int8.onnx" \
    "*/joiner-epoch-99-avg-1.int8.onnx" \
    "*/tokens.txt" \
    "*/test_wavs/*"
fi

if [ ! -f "$MODELS/$TTS_DIR/model.onnx" ]; then
  fetch "$BASE/tts-models/$TTS_TAR" "$DL/$TTS_TAR"
  tar -xjf "$DL/$TTS_TAR" -C "$MODELS"
fi

echo "models ready:"
ls -1 "$MODELS/$ASR_DIR" "$MODELS/$TTS_DIR"
```

- [ ] **Step 7: 赋予脚本可执行权限并启动下载**

```bash
chmod +x /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws/src/wheeltec_voice_offline/scripts/*.sh
```

若已有后台下载任务进行中（`third_party/downloads/`、`models/downloads/` 下有部分文件），脚本会通过 `curl -C -` 续传。模型约 578MB，慢网需要数小时，**不要让下载阻塞后续开发**；确认下载进度后继续 Task 2。

- [ ] **Step 8: 写初始 `config/offline_voice.yaml`（最终形态，后续任务只读不改）**

```yaml
offline_voice_node:
  ros__parameters:
    mic_device: "hw:CARD=XFMDPV0018,DEV=0"
    speaker_device: "plughw:CARD=Device,DEV=0"

    asr_model_dir: ""
    asr_num_threads: 2
    rule1_min_trailing_silence: 0.8
    rule2_min_trailing_silence: 1.6
    rule3_min_utterance_length: 20.0

    tts_model_dir: ""
    tts_model: ""
    tts_tokens: ""
    tts_lexicon: ""
    tts_dict_dir: ""
    tts_noise_scale: 0.667
    tts_noise_scale_w: 0.8
    tts_speed: 1.0
    tts_num_threads: 2

    greeting_pcm: ""
    greeting_text: "请问有什么指示。"
    greeting_timeout_ms: 3000
    tts_timeout_ms: 30000
    capture_chunk_ms: 100

    wake_words: ["小微小微", "小薇小薇", "小V小V", "小v小v", "你好小微", "你好小薇", "小星小星"]
```

- [ ] **Step 9: 写临时最小 `launch/offline_voice.launch.py`**

```python
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package='wheeltec_voice_offline',
            executable='offline_voice_node',
            name='offline_voice_node',
            output='screen',
        ),
    ])
```

- [ ] **Step 10: 编译并验证 stub**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
timeout 3 ros2 run wheeltec_voice_offline offline_voice_node || true
```

预期：编译成功；输出包含 `wheeltec_voice_offline stub started`；`timeout` 退出码 124（被正常杀死）。

- [ ] **Step 11: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add .gitignore src/wheeltec_voice_offline
git commit -m "feat: 工作空间骨架、下载脚本与 stub 节点"
```

---

## Task 2: 纯逻辑核心（audio_util / utterance_filter / voice_state_machine）

**Files:**
- Create: `include/wheeltec_voice_offline/audio_util.hpp`
- Create: `include/wheeltec_voice_offline/utterance_filter.hpp`
- Create: `include/wheeltec_voice_offline/voice_state_machine.hpp`
- Create: `src/audio_util.cpp`
- Create: `src/utterance_filter.cpp`
- Create: `src/voice_state_machine.cpp`
- Create: `test/test_audio_util.cpp`
- Create: `test/test_utterance_filter.cpp`
- Create: `test/test_voice_state_machine.cpp`
- Modify: `CMakeLists.txt`（替换为最终版）

- [ ] **Step 1: 写 `test/test_audio_util.cpp`**

```cpp
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wvo = wheeltec_voice_offline;

TEST(AudioUtil, Int16ToFloat) {
  const std::vector<int16_t> in{0, 32767, -32768};
  const auto out = wvo::Int16ToFloat(in.data(), in.size());
  ASSERT_EQ(out.size(), 3u);
  EXPECT_FLOAT_EQ(out[0], 0.0f);
  EXPECT_NEAR(out[1], 0.99997f, 1e-4f);
  EXPECT_FLOAT_EQ(out[2], -1.0f);
}

TEST(AudioUtil, FloatToInt16Clamps) {
  const std::vector<float> in{0.0f, 1.5f, -1.5f, 0.5f};
  const auto out = wvo::FloatToInt16(in.data(), in.size());
  ASSERT_EQ(out.size(), 4u);
  EXPECT_EQ(out[0], 0);
  EXPECT_EQ(out[1], 32767);
  EXPECT_EQ(out[2], -32767);
  EXPECT_NEAR(out[3], 16383, 1);
}
```

- [ ] **Step 2: 写 `test/test_utterance_filter.cpp`**

```cpp
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "wheeltec_voice_offline/utterance_filter.hpp"

namespace wvo = wheeltec_voice_offline;

namespace {
const std::vector<std::string> kWakeWords{"小微小微", "小薇小薇", "小V小V", "小v小v",
                                          "你好小微", "你好小薇", "小星小星"};
}

TEST(UtteranceFilter, RemovesWakeWordAndPunctuation) {
  EXPECT_EQ(wvo::NormalizeUtterance("小微小微，打开灯。", kWakeWords), "打开灯");
}

TEST(UtteranceFilter, RemovesInnerWakeWord) {
  EXPECT_EQ(wvo::NormalizeUtterance("嗯 小微小微 播放音乐", kWakeWords), "嗯播放音乐");
}

TEST(UtteranceFilter, KeepsDigitsEnglishAndCjk) {
  EXPECT_EQ(wvo::NormalizeUtterance("播放 3 首歌！", kWakeWords), "播放3首歌");
  EXPECT_EQ(wvo::NormalizeUtterance("你好, hello world?", kWakeWords), "你好helloworld");
}

TEST(UtteranceFilter, WakeWordOnlyCases) {
  EXPECT_TRUE(wvo::IsWakeWordOnly("小微小微。", kWakeWords));
  EXPECT_TRUE(wvo::IsWakeWordOnly(" 你好小薇！ ", kWakeWords));
  EXPECT_FALSE(wvo::IsWakeWordOnly("小微小微打开灯", kWakeWords));
  EXPECT_FALSE(wvo::IsWakeWordOnly("今天天气怎么样", kWakeWords));
}

TEST(UtteranceFilter, EmptyInput) {
  EXPECT_TRUE(wvo::NormalizeUtterance("", kWakeWords).empty());
  EXPECT_TRUE(wvo::IsWakeWordOnly("", kWakeWords));
  EXPECT_TRUE(wvo::IsWakeWordOnly("，。！？", kWakeWords));
}
```

- [ ] **Step 3: 写 `test/test_voice_state_machine.cpp`**

```cpp
#include <gtest/gtest.h>

#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wvo = wheeltec_voice_offline;

TEST(VoiceStateMachine, WakeFromIdleEntersGreeting) {
  wvo::VoiceStateMachine sm;
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
  EXPECT_TRUE(sm.OnWake());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kGreeting);
  EXPECT_FALSE(sm.OnWake());
}

TEST(VoiceStateMachine, GreetingDoneEntersListening) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnGreetingDone());
  sm.OnWake();
  EXPECT_TRUE(sm.OnGreetingDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kListening);
  EXPECT_FALSE(sm.OnGreetingDone());
}

TEST(VoiceStateMachine, SpeechRequestedFromListeningAndGreeting) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSpeechRequested());
  sm.OnWake();
  EXPECT_TRUE(sm.OnSpeechRequested());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kSpeaking);
  EXPECT_TRUE(sm.OnSpeechDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kListening);
  sm.OnWake();  // no-op while listening
  EXPECT_TRUE(sm.OnSpeechRequested());
}

TEST(VoiceStateMachine, SleepFromAnyStateEntersIdle) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSleep());
  sm.OnWake();
  EXPECT_TRUE(sm.OnSleep());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
  sm.OnWake();
  sm.OnGreetingDone();
  sm.OnSpeechRequested();
  EXPECT_TRUE(sm.OnSleep());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
}

TEST(VoiceStateMachine, SpeechDoneIgnoredWhenNotSpeaking) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSpeechDone());
  sm.OnWake();
  EXPECT_FALSE(sm.OnSpeechDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kGreeting);
}
```

- [ ] **Step 4: 写 `include/wheeltec_voice_offline/audio_util.hpp`**

```cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace wheeltec_voice_offline {

std::vector<float> Int16ToFloat(const int16_t * data, std::size_t n);
std::vector<int16_t> FloatToInt16(const float * data, std::size_t n);

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 5: 写 `src/audio_util.cpp`**

```cpp
#include "wheeltec_voice_offline/audio_util.hpp"

#include <algorithm>

namespace wheeltec_voice_offline {

std::vector<float> Int16ToFloat(const int16_t * data, std::size_t n) {
  std::vector<float> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    out[i] = static_cast<float>(data[i]) / 32768.0f;
  }
  return out;
}

std::vector<int16_t> FloatToInt16(const float * data, std::size_t n) {
  std::vector<int16_t> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    const float v = std::max(-1.0f, std::min(1.0f, data[i]));
    out[i] = static_cast<int16_t>(v * 32767.0f);
  }
  return out;
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 6: 写 `include/wheeltec_voice_offline/utterance_filter.hpp`**

```cpp
#pragma once

#include <string>
#include <vector>

namespace wheeltec_voice_offline {

// Removes the given wake words, whitespace and punctuation; keeps CJK, letters, digits.
std::string NormalizeUtterance(const std::string & text,
                               const std::vector<std::string> & wake_words = {});

// True when the utterance carries no content besides wake words / punctuation.
bool IsWakeWordOnly(const std::string & text, const std::vector<std::string> & wake_words);

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 7: 写 `src/utterance_filter.cpp`**

```cpp
#include "wheeltec_voice_offline/utterance_filter.hpp"

#include <cstddef>
#include <cstdint>

namespace wheeltec_voice_offline {
namespace {

char32_t NextCodepoint(const std::string & s, std::size_t & i) {
  const auto b0 = static_cast<unsigned char>(s[i]);
  if (b0 < 0x80) {
    ++i;
    return b0;
  }
  const std::size_t len = (b0 >> 5) == 0x6 ? 2 : (b0 >> 4) == 0xE ? 3 : 4;
  if (i + len > s.size()) {
    ++i;
    return 0xFFFD;
  }
  char32_t cp = len == 2 ? (b0 & 0x1F) : len == 3 ? (b0 & 0x0F) : (b0 & 0x07);
  for (std::size_t k = 1; k < len; ++k) {
    cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
  }
  i += len;
  return cp;
}

void AppendUtf8(std::string & out, char32_t cp) {
  if (cp < 0x80) {
    out.push_back(static_cast<char>(cp));
  } else if (cp < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

bool IsDroppable(char32_t cp) {
  if (cp <= 0x7F) {
    return cp <= 0x20 ||                      // control chars / spaces
           (cp >= 0x21 && cp <= 0x2F) ||      // ! " # $ % & ' ( ) * + , - . /
           (cp >= 0x3A && cp <= 0x40) ||      // : ; < = > ? @
           (cp >= 0x5B && cp <= 0x60) ||      // [ \ ] ^ _ `
           (cp >= 0x7B && cp <= 0x7E);        // { | } ~
  }
  return (cp >= 0x3000 && cp <= 0x303F) ||    // CJK symbols / punctuation
         (cp >= 0xFF00 && cp <= 0xFF0F) ||
         (cp >= 0xFF1A && cp <= 0xFF20) ||
         (cp >= 0xFF3B && cp <= 0xFF40) ||
         (cp >= 0xFF5B && cp <= 0xFF65) ||    // fullwidth brackets / halfwidth CJK punct
         cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D ||
         cp == 0x2026 || cp == 0x2014 || cp == 0x00B7;
}

void RemoveAll(std::string & s, const std::string & needle) {
  if (needle.empty()) {
    return;
  }
  std::size_t pos = 0;
  while ((pos = s.find(needle, pos)) != std::string::npos) {
    s.erase(pos, needle.size());
  }
}

}  // namespace

std::string NormalizeUtterance(const std::string & text,
                               const std::vector<std::string> & wake_words) {
  std::string stripped;
  std::size_t i = 0;
  while (i < text.size()) {
    const char32_t cp = NextCodepoint(text, i);
    if (!IsDroppable(cp)) {
      AppendUtf8(stripped, cp);
    }
  }
  for (const auto & word : wake_words) {
    std::string normalized_word;
    std::size_t j = 0;
    while (j < word.size()) {
      const char32_t cp = NextCodepoint(word, j);
      if (!IsDroppable(cp)) {
        AppendUtf8(normalized_word, cp);
      }
    }
    RemoveAll(stripped, normalized_word);
  }
  return stripped;
}

bool IsWakeWordOnly(const std::string & text, const std::vector<std::string> & wake_words) {
  return NormalizeUtterance(text, wake_words).empty();
}

}  // namespace wheeltec_voice_offline
```

注意：`0xFF5B-0xFF65` 覆盖全角标点，全角数字 `0xFF10-0xFF19` 不在剔除范围。

- [ ] **Step 8: 写 `include/wheeltec_voice_offline/voice_state_machine.hpp`**

```cpp
#pragma once

namespace wheeltec_voice_offline {

enum class VoiceState { kIdle, kGreeting, kListening, kSpeaking };

// Single-threaded transition table. Callers serialize access externally.
class VoiceStateMachine {
 public:
  VoiceState state() const { return state_; }

  bool OnWake();             // idle -> greeting
  bool OnSleep();            // any -> idle
  bool OnGreetingDone();     // greeting -> listening
  bool OnSpeechRequested();  // listening/greeting -> speaking
  bool OnSpeechDone();       // speaking -> listening

 private:
  VoiceState state_{VoiceState::kIdle};
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 9: 写 `src/voice_state_machine.cpp`**

```cpp
#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wheeltec_voice_offline {

bool VoiceStateMachine::OnWake() {
  if (state_ != VoiceState::kIdle) {
    return false;
  }
  state_ = VoiceState::kGreeting;
  return true;
}

bool VoiceStateMachine::OnSleep() {
  if (state_ == VoiceState::kIdle) {
    return false;
  }
  state_ = VoiceState::kIdle;
  return true;
}

bool VoiceStateMachine::OnGreetingDone() {
  if (state_ != VoiceState::kGreeting) {
    return false;
  }
  state_ = VoiceState::kListening;
  return true;
}

bool VoiceStateMachine::OnSpeechRequested() {
  if (state_ != VoiceState::kListening && state_ != VoiceState::kGreeting) {
    return false;
  }
  state_ = VoiceState::kSpeaking;
  return true;
}

bool VoiceStateMachine::OnSpeechDone() {
  if (state_ != VoiceState::kSpeaking) {
    return false;
  }
  state_ = VoiceState::kListening;
  return true;
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 10: 用最终版替换 `CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.16)
project(wheeltec_voice_offline)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(ament_cmake_gtest REQUIRED)
find_package(Threads REQUIRED)

# ---- sherpa-onnx ----
if(DEFINED ENV{SHERPA_ONNX_ROOT})
  set(SHERPA_ONNX_ROOT "$ENV{SHERPA_ONNX_ROOT}")
else()
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    set(_arch "linux-aarch64")
  else()
    set(_arch "linux-x64")
  endif()
  set(SHERPA_ONNX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/sherpa-onnx/${_arch}")
endif()

if(NOT EXISTS "${SHERPA_ONNX_ROOT}/include/sherpa-onnx/c-api/c-api.h")
  message(FATAL_ERROR
    "sherpa-onnx not found at ${SHERPA_ONNX_ROOT}. "
    "Run src/wheeltec_voice_offline/scripts/fetch_third_party.sh or set SHERPA_ONNX_ROOT.")
endif()

file(GLOB SHERPA_SHARED_LIBS CONFIGURE_DEPENDS "${SHERPA_ONNX_ROOT}/lib/*.so*")
if(NOT SHERPA_SHARED_LIBS)
  message(FATAL_ERROR "no sherpa-onnx shared libraries under ${SHERPA_ONNX_ROOT}/lib")
endif()

set(CMAKE_BUILD_RPATH "${SHERPA_ONNX_ROOT}/lib")
set(CMAKE_INSTALL_RPATH "${SHERPA_ONNX_ROOT}/lib")
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

find_library(ALSA_LIBRARY asound REQUIRED)

# ---- core library (no ROS dependency) ----
add_library(voice_core STATIC
  src/audio_util.cpp
  src/utterance_filter.cpp
  src/voice_state_machine.cpp
  src/greeting_player.cpp
  src/alsa_capture.cpp
  src/alsa_playback.cpp
  src/asr_engine.cpp
  src/tts_engine.cpp
)
target_include_directories(voice_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
  "${SHERPA_ONNX_ROOT}/include"
)
target_link_libraries(voice_core PUBLIC
  ${ALSA_LIBRARY}
  ${SHERPA_SHARED_LIBS}
  Threads::Threads
)
target_compile_options(voice_core PRIVATE -Wall -Wextra)

# ---- node ----
add_executable(offline_voice_node
  node/offline_voice_node.cpp
  src/offline_voice_node.cpp
)
target_link_libraries(offline_voice_node
  voice_core
  rclcpp::rclcpp
  std_msgs::std_msgs
  ament_index_cpp::ament_index_cpp
)

# ---- tools ----
add_executable(asr_file_test tools/asr_file_test.cpp)
target_link_libraries(asr_file_test voice_core)

add_executable(tts_file_test tools/tts_file_test.cpp)
target_link_libraries(tts_file_test voice_core)

# ---- tests ----
ament_add_gtest(test_audio_util test/test_audio_util.cpp)
target_link_libraries(test_audio_util voice_core)

ament_add_gtest(test_utterance_filter test/test_utterance_filter.cpp)
target_link_libraries(test_utterance_filter voice_core)

ament_add_gtest(test_voice_state_machine test/test_voice_state_machine.cpp)
target_link_libraries(test_voice_state_machine voice_core)

ament_add_gtest(test_greeting_player test/test_greeting_player.cpp)
target_link_libraries(test_greeting_player voice_core)

# ---- install ----
install(TARGETS offline_voice_node asr_file_test tts_file_test
  DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch config DESTINATION share/${PROJECT_NAME})
install(DIRECTORY assets DESTINATION share/${PROJECT_NAME})
install(PROGRAMS scripts/fetch_third_party.sh scripts/download_models.sh scripts/generate_greeting.sh
  DESTINATION share/${PROJECT_NAME}/scripts)

ament_package()
```

说明：本任务先创建 Task 3/4/5/6 的源文件占位会让 CMake 立刻失败，因此按任务顺序依次补齐；在本任务内先创建仅含 Task 2 四个源文件的最小可编译版本：把 `voice_core` 的源列表暂改为

```cmake
add_library(voice_core STATIC
  src/audio_util.cpp
  src/utterance_filter.cpp
  src/voice_state_machine.cpp
)
```

并暂时注释掉 `offline_voice_node`、三个 tools 可执行文件、`test_greeting_player`，以及 `install(DIRECTORY assets ...)`、`install(PROGRAMS scripts/...)` 两行（对应文件要到 Task 3/5/6/8 才存在）。Task 3/5/6 每完成一步把对应文件加回来。最终 Task 8 必须与上面的完整版一致。

- [ ] **Step 11: 编译并运行单元测试（确认先失败再通过）**

先只创建测试文件时因缺少头文件/实现而编译失败，这是预期的红灯；写完实现后：

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
colcon test --packages-select wheeltec_voice_offline
colcon test-result --verbose
```

预期：`test_audio_util`、`test_utterance_filter`、`test_voice_state_machine` 全部 PASSED，0 failures。

- [ ] **Step 12: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: 纯逻辑核心与单元测试（音频转换、唤醒词过滤、状态机）"
```

---

## Task 3: 音频抽象与问候三级回退 GreetingPlayer

**Files:**
- Create: `include/wheeltec_voice_offline/audio_io.hpp`
- Create: `include/wheeltec_voice_offline/greeting_player.hpp`
- Create: `src/greeting_player.cpp`
- Create: `test/test_greeting_player.cpp`
- Modify: `CMakeLists.txt`（把 `src/greeting_player.cpp`、`test_greeting_player` 加回）

- [ ] **Step 1: 写 `test/test_greeting_player.cpp`**

```cpp
#include <gtest/gtest.h>

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "wheeltec_voice_offline/audio_io.hpp"
#include "wheeltec_voice_offline/greeting_player.hpp"

namespace wvo = wheeltec_voice_offline;

namespace {

class FakeSink : public wvo::AudioSink {
 public:
  bool Play(const float * samples, int32_t n, int /*timeout_ms*/) override {
    last.assign(samples, samples + n);
    ++calls;
    return result;
  }
  void Abort() override {}
  std::vector<float> last;
  int calls{0};
  bool result{true};
};

class FakeSynth : public wvo::SpeechSynth {
 public:
  std::vector<float> Synthesize(const std::string & /*text*/) override {
    ++calls;
    return out;
  }
  std::vector<float> out{0.25f, -0.25f};
  int calls{0};
};

std::string WriteRawPcm(const std::string & name, const std::vector<int16_t> & samples) {
  const std::string path = ::testing::TempDir() + "/" + name;
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char *>(samples.data()),
          static_cast<std::streamsize>(samples.size() * sizeof(int16_t)));
  return path;
}

}

TEST(GreetingPlayer, UsesPcmFileWhenPresent) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  const auto path = WriteRawPcm("greeting_a.pcm", {0, 16384, -16384});
  EXPECT_TRUE(player.Play(path, "请问有什么指示", 1000));
  EXPECT_EQ(sink.calls, 1);
  EXPECT_EQ(synth.calls, 0);
  ASSERT_EQ(sink.last.size(), 3u);
  EXPECT_FLOAT_EQ(sink.last[1], 0.5f);
}

TEST(GreetingPlayer, FallsBackToTtsWhenFileMissing) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  EXPECT_TRUE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
  EXPECT_EQ(sink.calls, 1);
  ASSERT_EQ(sink.last.size(), 2u);
}

TEST(GreetingPlayer, SkipsWhenBothUnavailable) {
  FakeSink sink;
  FakeSynth synth;
  synth.out.clear();
  wvo::GreetingPlayer player(&sink, &synth);
  EXPECT_FALSE(player.Play(::testing::TempDir() + "/does-not-exist.pcm", "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
  EXPECT_EQ(sink.calls, 0);
}

TEST(GreetingPlayer, EmptyFileFallsBackToTts) {
  FakeSink sink;
  FakeSynth synth;
  wvo::GreetingPlayer player(&sink, &synth);
  const auto path = WriteRawPcm("greeting_empty.pcm", {});
  EXPECT_TRUE(player.Play(path, "请问有什么指示", 1000));
  EXPECT_EQ(synth.calls, 1);
}
```

- [ ] **Step 2: 写 `include/wheeltec_voice_offline/audio_io.hpp`**

```cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wheeltec_voice_offline {

// Sink for 16 kHz mono float samples in [-1, 1].
class AudioSink {
 public:
  virtual ~AudioSink() = default;

  // Blocking playback. timeout_ms <= 0 means no deadline.
  // Returns false on error, abort, or timeout.
  virtual bool Play(const float * samples, int32_t n, int timeout_ms) = 0;

  // Requests the current Play() call to stop early. Safe to call from another thread.
  virtual void Abort() = 0;
};

class SpeechSynth {
 public:
  virtual ~SpeechSynth() = default;

  // Returns 16 kHz mono samples, or an empty vector on failure.
  virtual std::vector<float> Synthesize(const std::string & text) = 0;
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 3: 写 `include/wheeltec_voice_offline/greeting_player.hpp`**

```cpp
#pragma once

#include <string>
#include <vector>

#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

// Plays the wake-up greeting with a three-step fallback:
// pre-recorded raw PCM file -> local TTS -> skip.
class GreetingPlayer {
 public:
  GreetingPlayer(AudioSink * sink, SpeechSynth * synth);

  // Returns true when something was handed to the sink.
  bool Play(const std::string & pcm_path, const std::string & fallback_text, int timeout_ms);

  // Reads a 16 kHz mono S16LE raw PCM file. Returns empty on missing/empty file.
  static std::vector<float> ReadRawPcm16(const std::string & path);

 private:
  AudioSink * sink_;
  SpeechSynth * synth_;
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 4: 写 `src/greeting_player.cpp`**

```cpp
#include "wheeltec_voice_offline/greeting_player.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wheeltec_voice_offline {

GreetingPlayer::GreetingPlayer(AudioSink * sink, SpeechSynth * synth)
    : sink_(sink), synth_(synth) {}

std::vector<float> GreetingPlayer::ReadRawPcm16(const std::string & path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    return {};
  }
  std::vector<char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  const std::size_t samples = bytes.size() / sizeof(int16_t);
  if (samples == 0) {
    return {};
  }
  return Int16ToFloat(reinterpret_cast<const int16_t *>(bytes.data()), samples);
}

bool GreetingPlayer::Play(const std::string & pcm_path,
                          const std::string & fallback_text,
                          int timeout_ms) {
  auto samples = ReadRawPcm16(pcm_path);
  if (samples.empty() && synth_ != nullptr && !fallback_text.empty()) {
    samples = synth_->Synthesize(fallback_text);
  }
  if (samples.empty()) {
    return false;
  }
  return sink_->Play(samples.data(), static_cast<int32_t>(samples.size()), timeout_ms);
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 5: 更新 CMakeLists（加回本任务的源文件与测试）**

在 `voice_core` 源列表中加入 `src/greeting_player.cpp`；开启 `test_greeting_player` 目标。

- [ ] **Step 6: 编译并跑测试**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
colcon test --packages-select wheeltec_voice_offline
colcon test-result --verbose
```

预期：4 个 `GreetingPlayer` 用例通过（另有前序测试）。

- [ ] **Step 7: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: 音频抽象与问候三级回退"
```

---

## Task 4: ALSA 采集与播放

> 执行期修正（代码审查后，以提交 498b5b7、ae6410f 为准）：`AlsaPlayback` 以
> `SND_PCM_NONBLOCK` 打开，写循环用 `snd_pcm_wait` 轮询并在每轮检查中止与截止时间；
> `snd_pcm_drain` 与 `-ESTRPIPE` 恢复均改为有界循环。`Abort()` 只置原子标志、不再跨线程
> 调用 ALSA（ALSA 句柄非线程安全），因此新增 `ResetAbort()`，`Play()` 本身不清除；Task 7
> 最终在 `audio_mutex_` 内、重新校验状态后、每次 `Play()` 前由节点清除，避免与在途播放竞争。
> `Play()` 入口统一计算截止时间，打开、写入、drain 共用同一期限。
> 采集与播放的 Open 都校验单声道与协商采样率，失败即报错关闭；采集遇到不可恢复错误时
> `Close()`，由上层重新打开。下方的原始代码块仅作历史参考。

**Files:**
- Create: `include/wheeltec_voice_offline/alsa_capture.hpp`
- Create: `include/wheeltec_voice_offline/alsa_playback.hpp`
- Create: `src/alsa_capture.cpp`
- Create: `src/alsa_playback.cpp`
- Modify: `CMakeLists.txt`（加回两个源文件）

- [ ] **Step 1: 写 `include/wheeltec_voice_offline/alsa_capture.hpp`**

```cpp
#pragma once

#include <cstdint>
#include <string>

#include <alsa/asoundlib.h>

namespace wheeltec_voice_offline {

class AlsaCapture {
 public:
  explicit AlsaCapture(std::string device, int sample_rate = 16000, int channels = 1);
  ~AlsaCapture();

  AlsaCapture(const AlsaCapture &) = delete;
  AlsaCapture & operator=(const AlsaCapture &) = delete;

  // Opens the device with up to 10 attempts and increasing backoff.
  bool Open();
  void Close();
  bool is_open() const { return handle_ != nullptr; }

  // Blocking read of `frames` frames of S16LE. Returns frames read,
  // 0 after a recovered xrun, or -1 on unrecoverable error.
  int Read(int16_t * buffer, int frames);

 private:
  std::string device_;
  int sample_rate_;
  int channels_;
  snd_pcm_t * handle_{nullptr};
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 2: 写 `src/alsa_capture.cpp`**

```cpp
#include "wheeltec_voice_offline/alsa_capture.hpp"

#include <chrono>
#include <cstdio>
#include <thread>
#include <utility>

namespace wheeltec_voice_offline {

AlsaCapture::AlsaCapture(std::string device, int sample_rate, int channels)
    : device_(std::move(device)), sample_rate_(sample_rate), channels_(channels) {}

AlsaCapture::~AlsaCapture() { Close(); }

bool AlsaCapture::Open() {
  if (handle_ != nullptr) {
    return true;
  }
  constexpr int kAttempts = 10;
  int err = 0;
  for (int attempt = 0; attempt < kAttempts; ++attempt) {
    err = snd_pcm_open(&handle_, device_.c_str(), SND_PCM_STREAM_CAPTURE, 0);
    if (err == 0) {
      break;
    }
    std::fprintf(stderr, "snd_pcm_open(%s) attempt %d failed: %s\n", device_.c_str(), attempt + 1,
                 snd_strerror(err));
    handle_ = nullptr;
    std::this_thread::sleep_for(std::chrono::milliseconds(200 * (attempt + 1)));
  }
  if (handle_ == nullptr) {
    std::fprintf(stderr, "cannot open capture device %s\n", device_.c_str());
    return false;
  }

  snd_pcm_hw_params_t * params = nullptr;
  snd_pcm_hw_params_alloca(&params);
  snd_pcm_hw_params_any(handle_, params);
  snd_pcm_hw_params_set_access(handle_, params, SND_PCM_ACCESS_RW_INTERLEAVED);
  snd_pcm_hw_params_set_format(handle_, params, SND_PCM_FORMAT_S16_LE);
  snd_pcm_hw_params_set_channels(handle_, params, channels_);
  unsigned int rate = static_cast<unsigned int>(sample_rate_);
  snd_pcm_hw_params_set_rate_near(handle_, params, &rate, 0);
  sample_rate_ = static_cast<int>(rate);

  unsigned int buffer_time = 500000;  // 500 ms
  snd_pcm_hw_params_set_buffer_time_near(handle_, params, &buffer_time, 0);
  unsigned int period_time = buffer_time / 4;
  snd_pcm_hw_params_set_period_time_near(handle_, params, &period_time, 0);

  err = snd_pcm_hw_params(handle_, params);
  if (err < 0) {
    std::fprintf(stderr, "snd_pcm_hw_params failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  snd_pcm_prepare(handle_);
  return true;
}

void AlsaCapture::Close() {
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
    snd_pcm_close(handle_);
    handle_ = nullptr;
  }
}

int AlsaCapture::Read(int16_t * buffer, int frames) {
  if (handle_ == nullptr) {
    return -1;
  }
  const snd_pcm_sframes_t n = snd_pcm_readi(handle_, buffer, frames);
  if (n == -EPIPE) {
    std::fprintf(stderr, "capture overrun, preparing\n");
    snd_pcm_prepare(handle_);
    return 0;
  }
  if (n == -ESTRPIPE) {
    std::fprintf(stderr, "capture suspend, resuming\n");
    while (snd_pcm_resume(handle_) == -EAGAIN) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    snd_pcm_prepare(handle_);
    return 0;
  }
  if (n == -EAGAIN) {
    snd_pcm_wait(handle_, 1000);
    return 0;
  }
  if (n < 0) {
    std::fprintf(stderr, "capture read failed: %s\n", snd_strerror(static_cast<int>(n)));
    snd_pcm_prepare(handle_);
    return -1;
  }
  return static_cast<int>(n);
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 3: 写 `include/wheeltec_voice_offline/alsa_playback.hpp`**

```cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <string>

#include <alsa/asoundlib.h>

#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

class AlsaPlayback : public AudioSink {
 public:
  explicit AlsaPlayback(std::string device, int sample_rate = 16000, int channels = 1);
  ~AlsaPlayback() override;

  AlsaPlayback(const AlsaPlayback &) = delete;
  AlsaPlayback & operator=(const AlsaPlayback &) = delete;

  bool Open();
  void Close();
  bool is_open() const { return handle_ != nullptr; }

  bool Play(const float * samples, int32_t n, int timeout_ms) override;
  void Abort() override;

 private:
  bool WriteAll(const int16_t * data, int32_t frames, int timeout_ms);

  std::string device_;
  int sample_rate_;
  int channels_;
  snd_pcm_t * handle_{nullptr};
  std::atomic<bool> abort_{false};
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 4: 写 `src/alsa_playback.cpp`**

```cpp
#include "wheeltec_voice_offline/alsa_playback.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
#include <utility>

#include "wheeltec_voice_offline/audio_util.hpp"

namespace wheeltec_voice_offline {
namespace {

constexpr int32_t kWriteChunkFrames = 1600;  // 100 ms at 16 kHz

bool TimeExpired(std::chrono::steady_clock::time_point deadline) {
  return std::chrono::steady_clock::now() > deadline;
}

}

AlsaPlayback::AlsaPlayback(std::string device, int sample_rate, int channels)
    : device_(std::move(device)), sample_rate_(sample_rate), channels_(channels) {}

AlsaPlayback::~AlsaPlayback() { Close(); }

bool AlsaPlayback::Open() {
  if (handle_ != nullptr) {
    return true;
  }
  int err = snd_pcm_open(&handle_, device_.c_str(), SND_PCM_STREAM_PLAYBACK, 0);
  if (err < 0) {
    std::fprintf(stderr, "cannot open playback device %s: %s\n", device_.c_str(),
                 snd_strerror(err));
    handle_ = nullptr;
    return false;
  }
  snd_pcm_hw_params_t * params = nullptr;
  snd_pcm_hw_params_alloca(&params);
  snd_pcm_hw_params_any(handle_, params);
  snd_pcm_hw_params_set_access(handle_, params, SND_PCM_ACCESS_RW_INTERLEAVED);
  snd_pcm_hw_params_set_format(handle_, params, SND_PCM_FORMAT_S16_LE);
  snd_pcm_hw_params_set_channels(handle_, params, channels_);
  unsigned int rate = static_cast<unsigned int>(sample_rate_);
  snd_pcm_hw_params_set_rate_near(handle_, params, &rate, 0);

  unsigned int buffer_time = 200000;  // 200 ms
  snd_pcm_hw_params_set_buffer_time_near(handle_, params, &buffer_time, 0);
  unsigned int period_time = 50000;   // 50 ms
  snd_pcm_hw_params_set_period_time_near(handle_, params, &period_time, 0);

  err = snd_pcm_hw_params(handle_, params);
  if (err < 0) {
    std::fprintf(stderr, "playback hw_params failed: %s\n", snd_strerror(err));
    Close();
    return false;
  }
  snd_pcm_prepare(handle_);
  return true;
}

void AlsaPlayback::Close() {
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
    snd_pcm_close(handle_);
    handle_ = nullptr;
  }
}

bool AlsaPlayback::Play(const float * samples, int32_t n, int timeout_ms) {
  abort_.store(false);
  if (!Open()) {
    return false;
  }
  const auto pcm = FloatToInt16(samples, static_cast<std::size_t>(n));
  const bool ok = WriteAll(pcm.data(), static_cast<int32_t>(pcm.size()), timeout_ms);
  if (!ok) {
    snd_pcm_drop(handle_);
    snd_pcm_prepare(handle_);
  }
  return ok;
}

bool AlsaPlayback::WriteAll(const int16_t * data, int32_t frames, int timeout_ms) {
  const auto deadline = timeout_ms > 0
                            ? std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms)
                            : std::chrono::steady_clock::time_point::max();
  int32_t written = 0;
  int consecutive_errors = 0;
  while (written < frames) {
    if (abort_.load()) {
      return false;
    }
    if (timeout_ms > 0 && TimeExpired(deadline)) {
      std::fprintf(stderr, "playback timeout after %d ms\n", timeout_ms);
      return false;
    }
    const int32_t chunk = std::min(kWriteChunkFrames, frames - written);
    const snd_pcm_sframes_t w = snd_pcm_writei(handle_, data + written, chunk);
    if (w == -EPIPE) {
      snd_pcm_prepare(handle_);
      continue;
    }
    if (w == -ESTRPIPE) {
      while (snd_pcm_resume(handle_) == -EAGAIN) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      snd_pcm_prepare(handle_);
      continue;
    }
    if (w < 0) {
      std::fprintf(stderr, "playback write failed: %s\n", snd_strerror(static_cast<int>(w)));
      if (++consecutive_errors >= 3) {
        return false;
      }
      snd_pcm_prepare(handle_);
      continue;
    }
    consecutive_errors = 0;
    written += static_cast<int32_t>(w);
  }
  snd_pcm_drain(handle_);
  return true;
}

void AlsaPlayback::Abort() {
  abort_.store(true);
  if (handle_ != nullptr) {
    snd_pcm_drop(handle_);
  }
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 5: 更新 CMakeLists（加回 `src/alsa_capture.cpp`、`src/alsa_playback.cpp`）**

- [ ] **Step 6: 编译并做一个无声卡/有声卡都不崩的冒烟**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
```

预期：编译通过。ALSA 行为在 Task 7/8 集成时验证（x86 用 `default`/`plughw:0,0`；Orin 用实际声卡名）。

- [ ] **Step 7: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: ALSA 采集与播放（含 xrun 恢复与中止）"
```

---

## Task 5: AsrEngine 与 asr_file_test

**Files:**
- Create: `include/wheeltec_voice_offline/asr_engine.hpp`
- Create: `src/asr_engine.cpp`
- Create: `tools/asr_file_test.cpp`
- Modify: `CMakeLists.txt`（加回源文件与工具）

- [ ] **Step 1: 写 `include/wheeltec_voice_offline/asr_engine.hpp`**

```cpp
#pragma once

#include <cstdint>
#include <string>

#include "sherpa-onnx/c-api/c-api.h"

namespace wheeltec_voice_offline {

struct AsrEndpointRules {
  float rule1_min_trailing_silence{0.8f};
  float rule2_min_trailing_silence{1.6f};
  float rule3_min_utterance_length{20.0f};
};

class AsrEngine {
 public:
  struct Options {
    std::string model_dir;
    std::string encoder;  // empty -> <model_dir>/encoder-epoch-99-avg-1.int8.onnx
    std::string decoder;  // empty -> <model_dir>/decoder-epoch-99-avg-1.int8.onnx
    std::string joiner;   // empty -> <model_dir>/joiner-epoch-99-avg-1.int8.onnx
    std::string tokens;   // empty -> <model_dir>/tokens.txt
    int num_threads{2};
    AsrEndpointRules rules;
  };

  explicit AsrEngine(const Options & options);
  ~AsrEngine();

  AsrEngine(const AsrEngine &) = delete;
  AsrEngine & operator=(const AsrEngine &) = delete;

  bool ok() const { return recognizer_ != nullptr && stream_ != nullptr; }

  // Feeds 16 kHz mono samples. Returns the final utterance text when an
  // endpoint is detected (the stream is reset automatically), otherwise "".
  std::string Accept(const float * samples, int32_t n);

  std::string PartialText() const;
  void Reset();

 private:
  Options options_;
  std::string encoder_path_;
  std::string decoder_path_;
  std::string joiner_path_;
  std::string tokens_path_;
  const SherpaOnnxOnlineRecognizer * recognizer_{nullptr};
  const SherpaOnnxOnlineStream * stream_{nullptr};
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 2: 写 `src/asr_engine.cpp`**

```cpp
#include "wheeltec_voice_offline/asr_engine.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace wheeltec_voice_offline {

AsrEngine::AsrEngine(const Options & options)
    : options_(options),
      encoder_path_(options.encoder.empty()
                        ? options.model_dir + "/encoder-epoch-99-avg-1.int8.onnx"
                        : options.encoder),
      decoder_path_(options.decoder.empty()
                        ? options.model_dir + "/decoder-epoch-99-avg-1.int8.onnx"
                        : options.decoder),
      joiner_path_(options.joiner.empty()
                       ? options.model_dir + "/joiner-epoch-99-avg-1.int8.onnx"
                       : options.joiner),
      tokens_path_(options.tokens.empty() ? options.model_dir + "/tokens.txt" : options.tokens) {
  if (options_.model_dir.empty() && options.encoder.empty()) {
    std::fprintf(stderr, "AsrEngine: model_dir is empty\n");
    return;
  }

  SherpaOnnxOnlineRecognizerConfig config;
  std::memset(&config, 0, sizeof(config));
  config.feat_config.sample_rate = 16000;
  config.feat_config.feature_dim = 80;
  config.model_config.transducer.encoder = encoder_path_.c_str();
  config.model_config.transducer.decoder = decoder_path_.c_str();
  config.model_config.transducer.joiner = joiner_path_.c_str();
  config.model_config.tokens = tokens_path_.c_str();
  config.model_config.num_threads = options_.num_threads;
  config.model_config.provider = "cpu";
  config.decoding_method = "greedy_search";
  config.max_active_paths = 4;
  config.enable_endpoint = 1;
  config.rule1_min_trailing_silence = options_.rules.rule1_min_trailing_silence;
  config.rule2_min_trailing_silence = options_.rules.rule2_min_trailing_silence;
  config.rule3_min_utterance_length = options_.rules.rule3_min_utterance_length;

  recognizer_ = SherpaOnnxCreateOnlineRecognizer(&config);
  if (recognizer_ == nullptr) {
    std::fprintf(stderr, "AsrEngine: failed to create recognizer (encoder=%s)\n",
                 encoder_path_.c_str());
    return;
  }
  stream_ = SherpaOnnxCreateOnlineStream(recognizer_);
  if (stream_ == nullptr) {
    std::fprintf(stderr, "AsrEngine: failed to create stream\n");
    SherpaOnnxDestroyOnlineRecognizer(recognizer_);
    recognizer_ = nullptr;
  }
}

AsrEngine::~AsrEngine() {
  if (stream_ != nullptr) {
    SherpaOnnxDestroyOnlineStream(stream_);
  }
  if (recognizer_ != nullptr) {
    SherpaOnnxDestroyOnlineRecognizer(recognizer_);
  }
}

std::string AsrEngine::Accept(const float * samples, int32_t n) {
  if (!ok()) {
    return "";
  }
  SherpaOnnxOnlineStreamAcceptWaveform(stream_, 16000, samples, n);
  while (SherpaOnnxIsOnlineStreamReady(recognizer_, stream_)) {
    SherpaOnnxDecodeOnlineStream(recognizer_, stream_);
  }
  if (!SherpaOnnxOnlineStreamIsEndpoint(recognizer_, stream_)) {
    return "";
  }
  const SherpaOnnxOnlineRecognizerResult * result =
      SherpaOnnxGetOnlineStreamResult(recognizer_, stream_);
  std::string text;
  if (result != nullptr && result->text != nullptr) {
    text = result->text;
  }
  SherpaOnnxDestroyOnlineRecognizerResult(result);
  SherpaOnnxOnlineStreamReset(recognizer_, stream_);
  return text;
}

std::string AsrEngine::PartialText() const {
  if (!ok()) {
    return "";
  }
  const SherpaOnnxOnlineRecognizerResult * result =
      SherpaOnnxGetOnlineStreamResult(recognizer_, stream_);
  std::string text;
  if (result != nullptr && result->text != nullptr) {
    text = result->text;
  }
  SherpaOnnxDestroyOnlineRecognizerResult(result);
  return text;
}

void AsrEngine::Reset() {
  if (ok()) {
    SherpaOnnxOnlineStreamReset(recognizer_, stream_);
  }
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 3: 写 `tools/asr_file_test.cpp`**

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/asr_engine.hpp"

namespace {

void Usage() {
  std::fprintf(stderr,
               "usage: asr_file_test --model-dir DIR --wav FILE [--num-threads N]\n");
}

bool ParseArgs(int argc, char ** argv, std::string & model_dir, std::string & wav,
               int & num_threads) {
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--model-dir") == 0 && i + 1 < argc) {
      model_dir = argv[++i];
    } else if (std::strcmp(argv[i], "--wav") == 0 && i + 1 < argc) {
      wav = argv[++i];
    } else if (std::strcmp(argv[i], "--num-threads") == 0 && i + 1 < argc) {
      num_threads = std::atoi(argv[++i]);
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", argv[i]);
      return false;
    }
  }
  return !model_dir.empty() && !wav.empty();
}

}

int main(int argc, char ** argv) {
  std::string model_dir;
  std::string wav;
  int num_threads = 2;
  if (!ParseArgs(argc, argv, model_dir, wav, num_threads)) {
    Usage();
    return 2;
  }

  const SherpaOnnxWave * wave = SherpaOnnxReadWave(wav.c_str());
  if (wave == nullptr) {
    std::fprintf(stderr, "failed to read wav: %s\n", wav.c_str());
    return 1;
  }
  if (wave->sample_rate != 16000) {
    std::fprintf(stderr, "expected 16 kHz wav, got %d\n", wave->sample_rate);
    SherpaOnnxFreeWave(wave);
    return 1;
  }

  wheeltec_voice_offline::AsrEngine::Options options;
  options.model_dir = model_dir;
  options.num_threads = num_threads;
  wheeltec_voice_offline::AsrEngine asr(options);
  if (!asr.ok()) {
    std::fprintf(stderr, "failed to create AsrEngine\n");
    SherpaOnnxFreeWave(wave);
    return 1;
  }

  const auto start = std::chrono::steady_clock::now();
  constexpr int32_t kChunk = 3200;  // 200 ms
  std::string final_text;
  for (int32_t offset = 0; offset + kChunk <= wave->num_samples; offset += kChunk) {
    const std::string text = asr.Accept(wave->samples + offset, kChunk);
    if (!text.empty()) {
      std::printf("endpoint: %s\n", text.c_str());
      final_text = text;
    }
  }

  const std::vector<float> silence(16000, 0.0f);  // 1 s trailing silence
  for (int32_t offset = 0; offset + kChunk <= static_cast<int32_t>(silence.size());
       offset += kChunk) {
    const std::string text = asr.Accept(silence.data() + offset, kChunk);
    if (!text.empty()) {
      std::printf("endpoint: %s\n", text.c_str());
      final_text = text;
      break;
    }
  }

  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  const double audio = static_cast<double>(wave->num_samples) / 16000.0;
  std::printf("final: %s\n", final_text.c_str());
  std::printf("audio %.3fs wall %.3fs rtf %.3f\n", audio, wall, wall / audio);

  SherpaOnnxFreeWave(wave);
  return final_text.empty() ? 1 : 0;
}
```

- [ ] **Step 4: 更新 CMakeLists（加回 `src/asr_engine.cpp`、`tools/asr_file_test.cpp`）**

- [ ] **Step 5: 编译并等模型下载完成后做冒烟**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
ros2 run wheeltec_voice_offline asr_file_test \
  --model-dir "$PWD/models/sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16" \
  --wav "$PWD/models/sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16/test_wavs/0.wav"
```

预期：打印 `endpoint: <非空文本>`、`final: <非空文本>`、`rtf < 1.0`，退出码 0。若模型未下载完，先运行 `scripts/download_models.sh` 等待完成。

- [ ] **Step 6: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: sherpa-onnx 流式 ASR 封装与文件测试工具"
```

---

## Task 6: TtsEngine、tts_file_test 与问候音频

> 执行期修正（以提交 f157c43、0f8edd2 为准）：`vits-zh-hf-fanchen-C` 的实际 onnx 文件名是
> `vits-zh-hf-fanchen-C.onnx`，所以 `TtsEngine` 在 `model` 为空时先找 `<model_dir>/model.onnx`，
> 不存在则取目录内唯一 `*.onnx`（0 个或多个报错）；`dict_dir` 在 v2.0.3 是 legacy 未使用
> 字段，不作为必需项。构造时用 `std::filesystem` 预检并打印缺失路径，目录遍历使用
> `error_code` 非抛异常写法。`scripts/download_models.sh` 的 `tts_ready()` 同步改为检查
> `vits-zh-hf-fanchen-C.onnx`。下方原始代码块仅作历史参考。

**Files:**
- Create: `include/wheeltec_voice_offline/tts_engine.hpp`
- Create: `src/tts_engine.cpp`
- Create: `tools/tts_file_test.cpp`
- Create: `scripts/generate_greeting.sh`
- Create: `assets/greeting.pcm`（工具生成）
- Modify: `CMakeLists.txt`（加回源文件、工具、asset install）

- [ ] **Step 1: 写 `include/wheeltec_voice_offline/tts_engine.hpp`**

```cpp
#pragma once

#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/audio_io.hpp"

namespace wheeltec_voice_offline {

class TtsEngine : public SpeechSynth {
 public:
  struct Options {
    std::string model_dir;
    std::string model;    // empty -> <model_dir>/model.onnx
    std::string tokens;   // empty -> <model_dir>/tokens.txt
    std::string lexicon;  // empty -> <model_dir>/lexicon.txt
    std::string dict_dir; // empty -> <model_dir>/dict
    float noise_scale{0.667f};
    float noise_scale_w{0.8f};
    float speed{1.0f};
    int num_threads{2};
  };

  explicit TtsEngine(const Options & options);
  ~TtsEngine() override;

  TtsEngine(const TtsEngine &) = delete;
  TtsEngine & operator=(const TtsEngine &) = delete;

  bool ok() const { return tts_ != nullptr; }
  int SampleRate() const { return sample_rate_; }

  std::vector<float> Synthesize(const std::string & text) override;

 private:
  const SherpaOnnxOfflineTts * tts_{nullptr};
  int sample_rate_{0};
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 2: 写 `src/tts_engine.cpp`**

```cpp
#include "wheeltec_voice_offline/tts_engine.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace wheeltec_voice_offline {

TtsEngine::TtsEngine(const Options & options) {
  const std::string model =
      options.model.empty() ? options.model_dir + "/model.onnx" : options.model;
  const std::string tokens =
      options.tokens.empty() ? options.model_dir + "/tokens.txt" : options.tokens;
  const std::string lexicon =
      options.lexicon.empty() ? options.model_dir + "/lexicon.txt" : options.lexicon;
  const std::string dict_dir =
      options.dict_dir.empty() ? options.model_dir + "/dict" : options.dict_dir;

  if (options.model_dir.empty() && options.model.empty()) {
    std::fprintf(stderr, "TtsEngine: model_dir is empty\n");
    return;
  }

  SherpaOnnxOfflineTtsConfig config;
  std::memset(&config, 0, sizeof(config));
  config.model.vits.model = model.c_str();
  config.model.vits.tokens = tokens.c_str();
  config.model.vits.lexicon = lexicon.c_str();
  config.model.vits.dict_dir = dict_dir.c_str();
  config.model.vits.noise_scale = options.noise_scale;
  config.model.vits.noise_scale_w = options.noise_scale_w;
  config.model.vits.length_scale = options.speed > 0.0f ? 1.0f / options.speed : 1.0f;
  config.model.num_threads = options.num_threads;
  config.model.provider = "cpu";
  config.model.debug = 0;
  config.max_num_sentences = 2;

  tts_ = SherpaOnnxCreateOfflineTts(&config);
  if (tts_ == nullptr) {
    std::fprintf(stderr, "TtsEngine: failed to create TTS (model=%s)\n", model.c_str());
    return;
  }
  sample_rate_ = SherpaOnnxOfflineTtsSampleRate(tts_);
  if (sample_rate_ != 16000) {
    std::fprintf(stderr, "TtsEngine: expected 16 kHz output, got %d\n", sample_rate_);
    SherpaOnnxDestroyOfflineTts(tts_);
    tts_ = nullptr;
    sample_rate_ = 0;
  }
}

TtsEngine::~TtsEngine() {
  if (tts_ != nullptr) {
    SherpaOnnxDestroyOfflineTts(tts_);
  }
}

std::vector<float> TtsEngine::Synthesize(const std::string & text) {
  if (tts_ == nullptr || text.empty()) {
    return {};
  }
  SherpaOnnxGenerationConfig config;
  std::memset(&config, 0, sizeof(config));
  config.speed = 1.0f;
  config.silence_scale = 0.2f;

  const SherpaOnnxGeneratedAudio * audio =
      SherpaOnnxOfflineTtsGenerateWithConfig(tts_, text.c_str(), &config, nullptr, nullptr);
  if (audio == nullptr || audio->samples == nullptr || audio->n <= 0) {
    if (audio != nullptr) {
      SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    }
    std::fprintf(stderr, "TtsEngine: synthesis failed for: %s\n", text.c_str());
    return {};
  }
  std::vector<float> out(audio->samples, audio->samples + audio->n);
  SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
  return out;
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 3: 写 `tools/tts_file_test.cpp`**

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "sherpa-onnx/c-api/c-api.h"
#include "wheeltec_voice_offline/audio_util.hpp"
#include "wheeltec_voice_offline/tts_engine.hpp"

namespace {

void Usage() {
  std::fprintf(stderr,
               "usage: tts_file_test --model-dir DIR --text TEXT --output out.wav "
               "[--raw out.pcm] [--speed 1.0] [--num-threads N]\n");
}

}

int main(int argc, char ** argv) {
  std::string model_dir;
  std::string text;
  std::string output;
  std::string raw;
  float speed = 1.0f;
  int num_threads = 2;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--model-dir") == 0 && i + 1 < argc) {
      model_dir = argv[++i];
    } else if (std::strcmp(argv[i], "--text") == 0 && i + 1 < argc) {
      text = argv[++i];
    } else if (std::strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
      output = argv[++i];
    } else if (std::strcmp(argv[i], "--raw") == 0 && i + 1 < argc) {
      raw = argv[++i];
    } else if (std::strcmp(argv[i], "--speed") == 0 && i + 1 < argc) {
      speed = std::strtof(argv[++i], nullptr);
    } else if (std::strcmp(argv[i], "--num-threads") == 0 && i + 1 < argc) {
      num_threads = std::atoi(argv[++i]);
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", argv[i]);
      Usage();
      return 2;
    }
  }
  if (model_dir.empty() || text.empty() || output.empty()) {
    Usage();
    return 2;
  }

  wheeltec_voice_offline::TtsEngine::Options options;
  options.model_dir = model_dir;
  options.speed = speed;
  options.num_threads = num_threads;
  wheeltec_voice_offline::TtsEngine tts(options);
  if (!tts.ok()) {
    std::fprintf(stderr, "failed to create TtsEngine\n");
    return 1;
  }

  const auto start = std::chrono::steady_clock::now();
  const std::vector<float> samples = tts.Synthesize(text);
  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  if (samples.empty()) {
    std::fprintf(stderr, "synthesis returned no samples\n");
    return 1;
  }

  if (SherpaOnnxWriteWave(samples.data(), static_cast<int32_t>(samples.size()), tts.SampleRate(),
                          output.c_str()) == 0) {
    std::fprintf(stderr, "failed to write %s\n", output.c_str());
    return 1;
  }

  if (!raw.empty()) {
    const auto pcm = wheeltec_voice_offline::FloatToInt16(samples.data(), samples.size());
    std::ofstream f(raw, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char *>(pcm.data()),
            static_cast<std::streamsize>(pcm.size() * sizeof(int16_t)));
  }

  const double duration = static_cast<double>(samples.size()) / tts.SampleRate();
  std::printf("samples %zu sample_rate %d duration %.3fs wall %.3fs rtf %.3f\n", samples.size(),
              tts.SampleRate(), duration, wall, wall / duration);
  return 0;
}
```

- [ ] **Step 4: 写 `scripts/generate_greeting.sh`**

```bash
#!/usr/bin/env bash
set -euo pipefail

PKG="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WS="$(cd "$PKG/../.." && pwd)"
RAW="$PKG/assets/greeting.pcm"

if ! command -v ros2 >/dev/null 2>&1; then
  echo "source /opt/ros/humble/setup.bash first"
  exit 1
fi

ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/vits-zh-hf-fanchen-C" \
  --text "请问有什么指示。" \
  --output /tmp/greeting.wav \
  --raw "$RAW"

echo "wrote $RAW"
```

- [ ] **Step 5: 更新 CMakeLists（加回 `src/tts_engine.cpp`、`tools/tts_file_test.cpp`、asset 目录 install）**

- [ ] **Step 6: 编译、合成问候语、验证**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$PWD/models/vits-zh-hf-fanchen-C" \
  --text "离线语音测试" --output /tmp/tts_test.wav
bash src/wheeltec_voice_offline/scripts/generate_greeting.sh
ls -l src/wheeltec_voice_offline/assets/greeting.pcm
aplay /tmp/greeting.wav   # 可听则人工确认音色与时长约 1.5-2.5 秒
```

预期：`tts_file_test` 打印 `duration` 与 `rtf`；`greeting.pcm` 约 40-100KB；`aplay` 能听到“请问有什么指示。”

排查：v2.0.3 头文件把 `vits.dict_dir` 标记为 legacy 字段（引擎可能已内置分词）。如果合成结果是噪音或不发音，先确认 `tokens.txt`/`lexicon.txt` 路径正确；仍失败则按设计文档 §9 的备选换 `vits-zh-aishell3`，并把结论记录到 README。

- [ ] **Step 7: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: sherpa-onnx 本地 TTS、合成工具与问候音频"
```

---

## Task 7: ROS 节点、参数、launch

> 执行期修正（以提交 f97832c、e515d79 为准）：TTS 模型文件名由 `TtsEngine` 自行解析，
> 节点不再 `RequireFile(model.onnx)`；新增 `audio_mutex_` 串行化问候播放与 TTS 合成/播报，
> 锁序固定为 `audio_mutex_` → `mutex_`。`ResetAbort()` 不再在唤醒回调调用，而是在持有
> `audio_mutex_` 且重新校验状态后、`Play()` 之前调用，避免清掉在途播放的中止标志。
> `capture_chunk_ms`、问候与播报超时必须为正（chunk 上限 1000ms）。`AlsaCapture` 新增
> `Abort()` 并以非阻塞方式读取，节点析构先 `Abort()` 再 `join`，避免设备异常时退出卡死。
> 后续最终审查修复：IDLE 状态下 `/feedback_words` 会播报且播完保持 IDLE（兼容旧系统休眠
> 确认语），唤醒时 `Abort()` 打断在途播报；采集打开 10 次重试后失败会 FATAL 并
> `rclcpp::shutdown()`；新增 `asr_tokens` 参数（为空时回退 `<asr_model_dir>/tokens.txt`）。
> 下方原始代码块仅作历史参考。

**Files:**
- Create: `include/wheeltec_voice_offline/offline_voice_node.hpp`
- Create: `src/offline_voice_node.cpp`
- Modify: `node/offline_voice_node.cpp`（stub → main）
- Modify: `launch/offline_voice.launch.py`（占位 → 完整）
- Modify: `config/offline_voice.yaml`（若 Task 1 已按最终版写，则无需改动）
- Modify: `CMakeLists.txt`

- [ ] **Step 1: 写 `include/wheeltec_voice_offline/offline_voice_node.hpp`**

```cpp
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/int8.hpp>
#include <std_msgs/msg/string.hpp>

#include "wheeltec_voice_offline/alsa_capture.hpp"
#include "wheeltec_voice_offline/alsa_playback.hpp"
#include "wheeltec_voice_offline/asr_engine.hpp"
#include "wheeltec_voice_offline/greeting_player.hpp"
#include "wheeltec_voice_offline/tts_engine.hpp"
#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wheeltec_voice_offline {

class OfflineVoiceNode : public rclcpp::Node {
 public:
  OfflineVoiceNode();
  ~OfflineVoiceNode() override;

 private:
  void LoadParameters();
  void AwakeCallback(const std_msgs::msg::Int8::SharedPtr msg);
  void VoiceFlagCallback(const std_msgs::msg::Int8::SharedPtr msg);
  void FeedbackCallback(const std_msgs::msg::String::SharedPtr msg);
  void CaptureLoop();
  void SpeechLoop();

  std::string mic_device_;
  std::string speaker_device_;
  AsrEngine::Options asr_options_;
  TtsEngine::Options tts_options_;
  std::string greeting_pcm_;
  std::string greeting_text_;
  int greeting_timeout_ms_{3000};
  int tts_timeout_ms_{30000};
  int capture_chunk_frames_{1600};
  std::vector<std::string> wake_words_;

  std::unique_ptr<AsrEngine> asr_;
  std::unique_ptr<TtsEngine> tts_;
  std::unique_ptr<AlsaPlayback> playback_;
  std::unique_ptr<AlsaCapture> capture_;
  std::unique_ptr<GreetingPlayer> greeting_;

  VoiceStateMachine sm_;
  std::mutex mutex_;
  std::mutex asr_mutex_;
  std::condition_variable cv_;
  std::deque<std::string> speech_queue_;
  bool shutdown_{false};
  std::atomic<int> voice_flag_{1};
  std::thread capture_thread_;
  std::thread speech_thread_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr words_pub_;
  rclcpp::Subscription<std_msgs::msg::Int8>::SharedPtr awake_sub_;
  rclcpp::Subscription<std_msgs::msg::Int8>::SharedPtr voice_flag_sub_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr feedback_sub_;
};

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 2: 写 `src/offline_voice_node.cpp`**

```cpp
#include "wheeltec_voice_offline/offline_voice_node.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <utility>

#include <ament_index_cpp/get_package_share_directory.hpp>

#include "wheeltec_voice_offline/audio_util.hpp"
#include "wheeltec_voice_offline/utterance_filter.hpp"

namespace wheeltec_voice_offline {
namespace {

void RequireFile(const std::string & path, const char * what) {
  if (!std::filesystem::is_regular_file(path)) {
    throw std::runtime_error(std::string("missing ") + what + ": " + path);
  }
}

}

OfflineVoiceNode::OfflineVoiceNode() : rclcpp::Node("offline_voice_node") {
  LoadParameters();

  asr_ = std::make_unique<AsrEngine>(asr_options_);
  if (!asr_->ok()) {
    throw std::runtime_error("failed to initialize ASR engine, check asr_model_dir");
  }
  tts_ = std::make_unique<TtsEngine>(tts_options_);
  if (!tts_->ok()) {
    throw std::runtime_error("failed to initialize TTS engine, check tts_model_dir");
  }
  playback_ = std::make_unique<AlsaPlayback>(speaker_device_);
  capture_ = std::make_unique<AlsaCapture>(mic_device_);
  greeting_ = std::make_unique<GreetingPlayer>(playback_.get(), tts_.get());

  words_pub_ = create_publisher<std_msgs::msg::String>("/voice_words", 10);
  awake_sub_ = create_subscription<std_msgs::msg::Int8>(
      "/awake_flag", 10, std::bind(&OfflineVoiceNode::AwakeCallback, this, std::placeholders::_1));
  voice_flag_sub_ = create_subscription<std_msgs::msg::Int8>(
      "/voice_flag", 10, std::bind(&OfflineVoiceNode::VoiceFlagCallback, this, std::placeholders::_1));
  feedback_sub_ = create_subscription<std_msgs::msg::String>(
      "/feedback_words", 10, std::bind(&OfflineVoiceNode::FeedbackCallback, this, std::placeholders::_1));

  capture_thread_ = std::thread(&OfflineVoiceNode::CaptureLoop, this);
  speech_thread_ = std::thread(&OfflineVoiceNode::SpeechLoop, this);

  RCLCPP_INFO(get_logger(), "offline voice ready: mic=%s speaker=%s", mic_device_.c_str(),
              speaker_device_.c_str());
}

OfflineVoiceNode::~OfflineVoiceNode() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    shutdown_ = true;
    speech_queue_.clear();
  }
  cv_.notify_all();
  if (playback_) {
    playback_->Abort();
  }
  if (capture_thread_.joinable()) {
    capture_thread_.join();
  }
  if (speech_thread_.joinable()) {
    speech_thread_.join();
  }
}

void OfflineVoiceNode::LoadParameters() {
  mic_device_ = declare_parameter<std::string>("mic_device", "hw:CARD=XFMDPV0018,DEV=0");
  speaker_device_ = declare_parameter<std::string>("speaker_device", "plughw:CARD=Device,DEV=0");

  asr_options_.model_dir = declare_parameter<std::string>("asr_model_dir", "");
  asr_options_.num_threads = declare_parameter<int>("asr_num_threads", 2);
  asr_options_.rules.rule1_min_trailing_silence =
      static_cast<float>(declare_parameter<double>("rule1_min_trailing_silence", 0.8));
  asr_options_.rules.rule2_min_trailing_silence =
      static_cast<float>(declare_parameter<double>("rule2_min_trailing_silence", 1.6));
  asr_options_.rules.rule3_min_utterance_length =
      static_cast<float>(declare_parameter<double>("rule3_min_utterance_length", 20.0));

  tts_options_.model_dir = declare_parameter<std::string>("tts_model_dir", "");
  tts_options_.model = declare_parameter<std::string>("tts_model", "");
  tts_options_.tokens = declare_parameter<std::string>("tts_tokens", "");
  tts_options_.lexicon = declare_parameter<std::string>("tts_lexicon", "");
  tts_options_.dict_dir = declare_parameter<std::string>("tts_dict_dir", "");
  tts_options_.noise_scale =
      static_cast<float>(declare_parameter<double>("tts_noise_scale", 0.667));
  tts_options_.noise_scale_w =
      static_cast<float>(declare_parameter<double>("tts_noise_scale_w", 0.8));
  tts_options_.speed = static_cast<float>(declare_parameter<double>("tts_speed", 1.0));
  tts_options_.num_threads = declare_parameter<int>("tts_num_threads", 2);

  greeting_pcm_ = declare_parameter<std::string>("greeting_pcm", "");
  greeting_text_ = declare_parameter<std::string>("greeting_text", "请问有什么指示。");
  greeting_timeout_ms_ = declare_parameter<int>("greeting_timeout_ms", 3000);
  tts_timeout_ms_ = declare_parameter<int>("tts_timeout_ms", 30000);
  const int chunk_ms = declare_parameter<int>("capture_chunk_ms", 100);
  capture_chunk_frames_ = 16000 * chunk_ms / 1000;
  wake_words_ = declare_parameter<std::vector<std::string>>(
      "wake_words", {"小微小微", "小薇小薇", "小V小V", "小v小v", "你好小微", "你好小薇", "小星小星"});

  if (asr_options_.model_dir.empty()) {
    throw std::runtime_error("parameter asr_model_dir is required");
  }
  if (!std::filesystem::is_directory(asr_options_.model_dir)) {
    throw std::runtime_error("asr_model_dir is not a directory: " + asr_options_.model_dir);
  }
  RequireFile(asr_options_.model_dir + "/encoder-epoch-99-avg-1.int8.onnx", "ASR encoder");
  RequireFile(asr_options_.model_dir + "/decoder-epoch-99-avg-1.int8.onnx", "ASR decoder");
  RequireFile(asr_options_.model_dir + "/joiner-epoch-99-avg-1.int8.onnx", "ASR joiner");
  RequireFile(asr_options_.model_dir + "/tokens.txt", "ASR tokens");

  if (tts_options_.model_dir.empty()) {
    throw std::runtime_error("parameter tts_model_dir is required");
  }
  if (!std::filesystem::is_directory(tts_options_.model_dir)) {
    throw std::runtime_error("tts_model_dir is not a directory: " + tts_options_.model_dir);
  }
  RequireFile(tts_options_.model.empty() ? tts_options_.model_dir + "/model.onnx"
                                         : tts_options_.model,
              "TTS model");
  RequireFile(tts_options_.tokens.empty() ? tts_options_.model_dir + "/tokens.txt"
                                          : tts_options_.tokens,
              "TTS tokens");
  RequireFile(tts_options_.lexicon.empty() ? tts_options_.model_dir + "/lexicon.txt"
                                           : tts_options_.lexicon,
              "TTS lexicon");

  if (greeting_pcm_.empty()) {
    greeting_pcm_ = ament_index_cpp::get_package_share_directory("wheeltec_voice_offline") +
                    "/assets/greeting.pcm";
  }
}

void OfflineVoiceNode::AwakeCallback(const std_msgs::msg::Int8::SharedPtr msg) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (msg->data != 0) {
    if (sm_.OnWake()) {
      RCLCPP_INFO(get_logger(), "awake -> greeting");
      playback_->ResetAbort();
      cv_.notify_all();
    }
    return;
  }
  if (sm_.OnSleep()) {
    RCLCPP_INFO(get_logger(), "sleep -> idle");
    speech_queue_.clear();
    playback_->Abort();
    cv_.notify_all();
  }
}

void OfflineVoiceNode::VoiceFlagCallback(const std_msgs::msg::Int8::SharedPtr msg) {
  voice_flag_.store(msg->data);
}

void OfflineVoiceNode::FeedbackCallback(const std_msgs::msg::String::SharedPtr msg) {
  if (msg->data.empty()) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  if (sm_.state() == VoiceState::kIdle) {
    RCLCPP_WARN(get_logger(), "drop feedback while idle: %s", msg->data.c_str());
    return;
  }
  speech_queue_.push_back(msg->data);
  if (sm_.state() == VoiceState::kGreeting) {
    RCLCPP_INFO(get_logger(), "queued feedback until greeting ends: %s", msg->data.c_str());
    return;
  }
  if (sm_.OnSpeechRequested()) {
    RCLCPP_INFO(get_logger(), "speaking: %s", msg->data.c_str());
    cv_.notify_all();
  }
}

void OfflineVoiceNode::CaptureLoop() {
  std::vector<int16_t> pcm(static_cast<std::size_t>(capture_chunk_frames_));
  while (rclcpp::ok()) {
    VoiceState state;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      if (shutdown_) {
        break;
      }
      state = sm_.state();
      if (state == VoiceState::kIdle || state == VoiceState::kSpeaking) {
        cv_.wait_for(lock, std::chrono::milliseconds(50), [this] { return shutdown_; });
        if (shutdown_) {
          break;
        }
        state = sm_.state();
      }
    }

    if (state == VoiceState::kIdle) {
      capture_->Close();
      continue;
    }

    if (state == VoiceState::kGreeting) {
      capture_->Close();
      const bool played = greeting_->Play(greeting_pcm_, greeting_text_, greeting_timeout_ms_);
      RCLCPP_INFO(get_logger(), "greeting %s", played ? "played" : "skipped (no audio)");
      std::lock_guard<std::mutex> lock(mutex_);
      if (sm_.state() == VoiceState::kGreeting) {
        sm_.OnGreetingDone();
        {
          std::lock_guard<std::mutex> asr_lock(asr_mutex_);
          asr_->Reset();
        }
        if (!speech_queue_.empty() && sm_.OnSpeechRequested()) {
          cv_.notify_all();
        }
      }
      continue;
    }

    if (!capture_->is_open() && !capture_->Open()) {
      RCLCPP_ERROR(get_logger(), "cannot open capture device %s", mic_device_.c_str());
      std::this_thread::sleep_for(std::chrono::seconds(1));
      continue;
    }

    const int frames = capture_->Read(pcm.data(), capture_chunk_frames_);
    if (frames <= 0) {
      continue;
    }
    if (state == VoiceState::kSpeaking) {
      continue;  // drain and discard while speaking
    }

    const auto floats = Int16ToFloat(pcm.data(), static_cast<std::size_t>(frames));
    std::string text;
    {
      std::lock_guard<std::mutex> asr_lock(asr_mutex_);
      text = asr_->Accept(floats.data(), static_cast<int32_t>(floats.size()));
    }
    if (text.empty()) {
      continue;
    }
    if (IsWakeWordOnly(text, wake_words_)) {
      RCLCPP_INFO(get_logger(), "drop wake-word-only utterance: %s", text.c_str());
      continue;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (sm_.state() != VoiceState::kListening) {
      RCLCPP_INFO(get_logger(), "drop utterance (state changed): %s", text.c_str());
      continue;
    }
    std_msgs::msg::String out;
    out.data = text;
    words_pub_->publish(out);
    RCLCPP_INFO(get_logger(), "published voice_words: %s", text.c_str());
  }
  if (capture_) {
    capture_->Close();
  }
}

void OfflineVoiceNode::SpeechLoop() {
  while (rclcpp::ok()) {
    std::string text;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this] {
        return shutdown_ ||
               (sm_.state() == VoiceState::kSpeaking && !speech_queue_.empty());
      });
      if (shutdown_) {
        break;
      }
      text = std::move(speech_queue_.front());
      speech_queue_.pop_front();
    }

    const auto samples = tts_->Synthesize(text);
    if (samples.empty()) {
      RCLCPP_WARN(get_logger(), "tts failed: %s", text.c_str());
    } else {
      bool still_speaking = false;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        still_speaking = !shutdown_ && sm_.state() == VoiceState::kSpeaking;
      }
      if (still_speaking) {
        playback_->Play(samples.data(), static_cast<int32_t>(samples.size()), tts_timeout_ms_);
      }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (shutdown_) {
      break;
    }
    if (sm_.state() == VoiceState::kSpeaking && speech_queue_.empty()) {
      sm_.OnSpeechDone();
      {
        std::lock_guard<std::mutex> asr_lock(asr_mutex_);
        asr_->Reset();
      }
      cv_.notify_all();
    }
  }
}

}  // namespace wheeltec_voice_offline
```

- [ ] **Step 3: 把 `node/offline_voice_node.cpp` 改为正式 main**

```cpp
#include <exception>

#include <rclcpp/rclcpp.hpp>

#include "wheeltec_voice_offline/offline_voice_node.hpp"

int main(int argc, char ** argv) {
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<wheeltec_voice_offline::OfflineVoiceNode>();
    rclcpp::spin(node);
  } catch (const std::exception & e) {
    RCLCPP_FATAL(rclcpp::get_logger("offline_voice_node"), "startup failed: %s", e.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}
```

- [ ] **Step 4: 写完整 `launch/offline_voice.launch.py`**

```python
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    default_models = os.environ.get(
        'WHEELTEC_OFFLINE_MODELS',
        os.path.join(os.path.expanduser('~'), 'Voice_Interaction_Robot',
                     'wheeltec_offline_ws', 'models'))
    default_config = os.path.join(
        get_package_share_directory('wheeltec_voice_offline'), 'config', 'offline_voice.yaml')

    return LaunchDescription([
        DeclareLaunchArgument('models_dir', default_value=default_models),
        DeclareLaunchArgument('mic_device', default_value='hw:CARD=XFMDPV0018,DEV=0'),
        DeclareLaunchArgument('speaker_device', default_value='plughw:CARD=Device,DEV=0'),
        DeclareLaunchArgument('config_file', default_value=default_config),
        Node(
            package='wheeltec_voice_offline',
            executable='offline_voice_node',
            name='offline_voice_node',
            output='screen',
            parameters=[
                LaunchConfiguration('config_file'),
                {
                    'mic_device': LaunchConfiguration('mic_device'),
                    'speaker_device': LaunchConfiguration('speaker_device'),
                    'asr_model_dir': [LaunchConfiguration('models_dir'),
                                      '/sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16'],
                    'tts_model_dir': [LaunchConfiguration('models_dir'), '/vits-zh-hf-fanchen-C'],
                },
            ],
        ),
    ])
```

- [ ] **Step 5: 编译并验证参数错误与正常启动**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash

# 1) 缺少模型目录必须启动即失败
ros2 run wheeltec_voice_offline offline_voice_node ; echo "exit=$?"
```

预期：打印 `startup failed: ... asr_model_dir ...`，`exit=1`。

```bash
# 2) 正常启动（x86 用本机声卡名，需先 arecord -l / aplay -l 确认）
timeout 8 ros2 launch wheeltec_voice_offline offline_voice.launch.py \
  mic_device:=default speaker_device:=default || true
```

预期：日志出现 `offline voice ready`，无崩溃；8 秒后超时退出。

- [ ] **Step 6: 用话题手工驱动状态机（无麦克风阵列时）**

终端 A：

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source install/setup.bash
ros2 launch wheeltec_voice_offline offline_voice.launch.py mic_device:=default speaker_device:=default
```

终端 B：

```bash
source /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws/install/setup.bash
ros2 topic pub -1 /awake_flag std_msgs/msg/Int8 "{data: 1}"
ros2 topic pub -1 /feedback_words std_msgs/msg/String "{data: '你好，我是星刃'}"
ros2 topic echo /voice_words   # 对麦克风说话后应看到整句文本
ros2 topic pub -1 /awake_flag std_msgs/msg/Int8 "{data: 0}"
```

预期顺序：`awake -> greeting` → `greeting played` → 播报“你好，我是星刃” → 播报期间 `drop utterance` 不出现误发布 → `sleep -> idle`。对麦克风说“小微小微 打开灯”，终端应发布 `voice_words: 小微小微 打开灯`（整句、含唤醒词，与旧节点一致）。

- [ ] **Step 7: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline
git commit -m "feat: ROS 离线语音节点、参数与 launch"
```

---

## Task 8: 旧系统 bringup、README、整体验证

**Files:**
- Create: `launch/bringup_offline.launch.py`
- Create: `README.md`
- Verify: 全部测试 + 冒烟

- [ ] **Step 1: 写 `launch/bringup_offline.launch.py`**

```python
import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def _include(package, launch_file):
    return IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            os.path.join(get_package_share_directory(package), 'launch', launch_file)))


def generate_launch_description():
    mic_driver = Node(
        package='wheeltec_mic_aiui',
        executable='wheeltec_mic',
        name='wheeltec_mic',
        output='screen',
        parameters=[{
            'usart_port_name': '/dev/wheeltec_mic',
            'serial_baud_rate': 115200,
        }],
    )

    chat_node = Node(
        package='wheeltec_mic_aiui',
        executable='chat_service',
        output='screen',
        condition=IfCondition(LaunchConfiguration('use_chat')),
    )

    command_node = Node(
        package='wheeltec_mic_aiui',
        executable='command_recognition',
        output='screen',
        condition=IfCondition(LaunchConfiguration('use_commands')),
    )

    return LaunchDescription([
        DeclareLaunchArgument('use_chat', default_value='true'),
        DeclareLaunchArgument('use_commands', default_value='true'),
        DeclareLaunchArgument('models_dir', default_value=os.environ.get(
            'WHEELTEC_OFFLINE_MODELS',
            os.path.join(os.path.expanduser('~'), 'Voice_Interaction_Robot',
                         'wheeltec_offline_ws', 'models'))),
        DeclareLaunchArgument('mic_device', default_value='hw:CARD=XFMDPV0018,DEV=0'),
        DeclareLaunchArgument('speaker_device', default_value='plughw:CARD=Device,DEV=0'),
        mic_driver,
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(
                os.path.join(get_package_share_directory('wheeltec_voice_offline'),
                             'launch', 'offline_voice.launch.py')),
            launch_arguments={
                'models_dir': LaunchConfiguration('models_dir'),
                'mic_device': LaunchConfiguration('mic_device'),
                'speaker_device': LaunchConfiguration('speaker_device'),
            }.items(),
        ),
        _include('ollama_ros_chat', 'ollama_ros_chat.launch.py'),
        chat_node,
        command_node,
    ])
```

说明：`chat_service`（C++ 节点 `chat_node`，服务客户端）与 `ollama_ros_chat` 的 `chat_service`（服务端）必须成对存在，这是旧系统的既有结构。`command_recognition` 与 `chat_service` 同时订阅 `/voice_words`，命令词会同时得到两种回复——这是旧系统 `mic_start.launch.py` 的既有行为，不是本包引入的问题；不需要时用 `use_commands:=false`。

- [ ] **Step 2: 写 `README.md`**

```markdown
# wheeltec_voice_offline

Wheeltec 轮式机器人的离线语音前端：本地流式 ASR + 本地 TTS，替换旧工作空间中的 `wheeltec_mic_aiui` 节点。大模型对话仍走旧包的 `chat_service`（联网）。

## 依赖

- ROS 2 Humble、`libasound2-dev`、`alsa-utils`
- sherpa-onnx v2.0.3 预编译 shared 库（`third_party/`，不入库）
- 模型：`sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16`、`vits-zh-hf-fanchen-C`（`models/`，不入库）

## 获取第三方库与模型

```bash
bash src/wheeltec_voice_offline/scripts/fetch_third_party.sh
bash src/wheeltec_voice_offline/scripts/download_models.sh   # 约 578MB，支持断点续传
```

下载走 `gh-proxy.com` 镜像。慢网可重复执行脚本续传。

## 编译

```bash
cd ~/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
```

`SHERPA_ONNX_ROOT` 未设置时按架构自动选择 `third_party/sherpa-onnx/linux-x64` 或 `linux-aarch64`。

## 运行

1. 先 `source` 旧工作空间（提供 `wheeltec_mic`、`chat_service`、`command_recognition`、`ollama_ros_chat`）：

   ```bash
   source ~/Voice_Interaction_Robot/wheeltec_ros2/install/setup.bash
   source ~/Voice_Interaction_Robot/wheeltec_offline_ws/install/setup.bash
   ```

2. 确认声卡（部署机必须做）：

   ```bash
   arecord -l
   aplay -l
   ```

   把 `hw:CARD=...,DEV=0` / `plughw:CARD=...,DEV=0` 填入 `launch` 参数或 `config/offline_voice.yaml`。

3. 只启动离线语音节点（调试用）：

   ```bash
   ros2 launch wheeltec_voice_offline offline_voice.launch.py
   ```

4. 启动完整离线对话（麦克风驱动 + 离线语音 + LLM + 命令词）：

   ```bash
   ros2 launch wheeltec_voice_offline bringup_offline.launch.py
   ```

   在线/离线二选一：在线继续用旧 `aiui_chat.launch.py`。**新旧语音节点不能同时运行**，会抢占 ALSA 设备并重复发布 `/voice_words`。

## 常见问题

- **断网时不再出现“请问有什么指示”卡死**：问候语使用本地预录 PCM（`assets/greeting.pcm`），缺失时回退本地 TTS，再失败直接进入聆听；所有播放都有超时。
- **模型路径为空**：节点启动即报错退出，按日志补齐 `asr_model_dir`、`tts_model_dir`。
- **Orin 上 RTF 偏高**：用 `asr_file_test` / `tts_file_test` 测 RTF；TTS 可换更小模型。

## 测试

```bash
colcon test --packages-select wheeltec_voice_offline
colcon test-result --verbose
```

## 参考

- 设计文档：`docs/superpowers/specs/2026-11-26-offline-voice-design.md`
- 实现计划：`docs/superpowers/plans/2026-11-26-offline-voice-implementation.md`
- sherpa-onnx：https://github.com/k2-fsa/sherpa-onnx
```

- [ ] **Step 3: 最终 CMake 与完整构建**

确认 `CMakeLists.txt` 已包含全部 `src/*.cpp`、三个可执行文件、四个测试目标与 install 规则（与 Task 2 Step 10 完整版一致）。

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
source /opt/ros/humble/setup.bash
rm -rf build install log
colcon build --symlink-install --packages-select wheeltec_voice_offline
source install/setup.bash
colcon test --packages-select wheeltec_voice_offline
colcon test-result --verbose
```

预期：clean build 成功；全部 gtest 通过，0 failures 0 errors。

- [ ] **Step 4: 端到端冒烟（x86，普通麦克风/音箱）**

```bash
source /opt/ros/humble/setup.bash
source ~/Voice_Interaction_Robot/wheeltec_ros2/install/setup.bash 2>/dev/null || true
source ~/Voice_Interaction_Robot/wheeltec_offline_ws/install/setup.bash
ros2 launch wheeltec_voice_offline bringup_offline.launch.py \
  mic_device:=default speaker_device:=default use_chat:=false use_commands:=false &
sleep 5
ros2 topic pub -1 /awake_flag std_msgs/msg/Int8 "{data: 1}"
# 对麦克风说：“小微小微 打开灯”
sleep 10
ros2 topic pub -1 /feedback_words std_msgs/msg/String "{data: '测试播报'}"
sleep 8
ros2 topic pub -1 /awake_flag std_msgs/msg/Int8 "{data: 0}"
```

预期：听到问候语；`/voice_words` 出现整句；听到“测试播报”；播报期间无自听发布；休眠后停止采集。

- [ ] **Step 5: 提交**

```bash
cd /home/lhy/Voice_Interaction_Robot/wheeltec_offline_ws
git add src/wheeltec_voice_offline docs
git commit -m "feat: 旧系统 bringup launch 与 README，完成整体验证"
```

- [ ] **Step 6: 记录 Orin 部署待办（不阻塞本计划完成）**

在 README 的“运行”之后补一节，写明部署步骤（已在设计文档 §10）：拷贝 `linux-aarch64` 库与 `models/`、`arecord -l` 确认声卡、原生 colcon 编译、`asr_file_test`/`tts_file_test` 测 RTF、切换 launch。真机 10 次连续验证与 RTF 数据在 Orin 上执行后补录。

---

## 计划自检

- 设计文档 §5 话题：`/awake_flag`（订阅，Task 7）、`/voice_flag`（订阅，Task 7 记录值）、`/feedback_words`（订阅，Task 7）、`/voice_words`（发布整句，Task 7）。✔
- §6 状态机：Task 2 实现并单测，Task 7 接入线程与超时。✔
- §7 组件：AlsaCapture/AlsaPlayback（Task 4）、AsrEngine（Task 5）、TtsEngine（Task 6）、GreetingPlayer（Task 3）、OfflineVoiceNode（Task 7）。线程模型与半双工在 Task 7 实现。✔
- §8 参数：Task 1 的 yaml 与 Task 7 的 `LoadParameters` 参数名逐项对应（新增 `greeting_text`、`asr_num_threads`、`tts_num_threads` 为必需补充）。✔
- §9 模型：Task 1 下载脚本、Task 5/6 实际使用。✔
- §10 构建部署：Task 1 脚本、CMake RPATH、README 步骤。✔
- §11 错误处理：模型缺失启动失败（Task 7）、ALSA 重试（Task 4）、播放超时与 xrun（Task 4/7）、问候三级回退（Task 3）、唤醒词整句丢弃（Task 2/7）、TTS 失败丢弃并恢复聆听（Task 7）。✔
- §12 测试：六个 gtest 文件（audio_util、utterance_filter、voice_state_machine、greeting_player、asr_engine、tts_engine）+ 两个工具 + 真机冒烟（Task 8）。✔
- §13 不做项：未修改旧项目任何文件；未引入回声消除；未实现本地 LLM。✔
- 参数名一致性：`asr_model_dir`、`tts_model_dir`、`greeting_pcm`、`greeting_timeout_ms`、`tts_timeout_ms`、`capture_chunk_ms`、`rule1_min_trailing_silence`、`rule2_min_trailing_silence`、`rule3_min_utterance_length`、`wake_words` 在 yaml、`LoadParameters`、launch 中一致。✔
- 类型一致性：`AudioSink::Play(const float*, int32_t, int)`、`SpeechSynth::Synthesize(const std::string&)`、`AsrEngine::Accept(const float*, int32_t)` 在所有调用点一致。✔
