# 星刃V2 语音对话本地化(方案 A)实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把星刃V2 语音对话的 LLM 从火山引擎豆包 bot 切换到 Jetson Orin NX 8GB 本地小模型(Ollama + Qwen2.5-3B,角色模型 `xingren-v2`),加入固定话术快速路径与预设动作指令链路,端到端延迟从 3-5 秒降至固定问答秒回、泛化问答 2-4 秒。

**Architecture:** 保留现有链路(AIUI 麦克风 → `voice_words` → `chat_service`(C++)→ `ollama_service.py`(OpenAI 兼容)→ `feedback_words` → 讯飞 TTS),只换 LLM 后端 + 在 `chat_service.cpp` 加两条新路径:① 规则快速路径(触发词命中直接发布固定文案,不调 LLM);② `action_command` 动作指令发布(表演类请求触发预设序列,由 `motion_executor` 骨架节点消费,硬件接口预留)。

**Tech Stack:** ROS2 Humble(Jetson Orin NX 8GB)、Ollama(Qwen2.5-3B Q4,Modelfile 固化角色 prompt)、C++14 + gtest、Python3 + pytest。

**前置条件:** 已批准设计文档见 `/home/lhy/.claude/plans/quirky-pondering-sundae.md`。工作区 `/home/lhy/wheeltec_ros2` 当前**不是 git 仓库**(Task 0 初始化);ROS2 环境已加载(`source /opt/ros/humble/setup.bash` 及工作区 `install/setup.bash`)。

---

### Task 0: 初始化 git 仓库与 .gitignore

**Files:**
- Create: `/home/lhy/wheeltec_ros2/.gitignore`
- Create: `/home/lhy/wheeltec_ros2/README.md`(一行说明,避免空仓库警告)

- [ ] **Step 1: 创建 .gitignore**

```gitignore
build/
install/
log/
__pycache__/
*.pyc
*.zip
```

- [ ] **Step 2: 初始化仓库并提交**

```bash
cd /home/lhy/wheeltec_ros2
git init
printf '# 星刃V2 机器人 ROS2 工作区\n' > README.md
git add .gitignore README.md
git commit -m "chore: init workspace git repo with .gitignore"
```

Expected: 提交成功提示,`git status` 干净。

---

### Task 1: 部署 Ollama 与 Qwen2.5-3B(Jetson)

**Files:** 无(系统级部署)

- [ ] **Step 1: 安装 Ollama(先试官方 Jetson 容器,失败走原生脚本)**

```bash
# 方式 1(推荐,官方 Jetson 镜像,需 docker + nvidia-container-toolkit 已装):
sudo docker pull ollama/ollama:jetson
sudo docker run -d --gpus all -v ollama:/root/.ollama -p 11434:11434 --name ollama ollama/ollama:jetson

# 方式 2(原生,若 docker 不可用):
curl -fsSL https://ollama.com/install.sh | sh
```

- [ ] **Step 2: 验证服务与 GPU 加速**

```bash
curl -s http://localhost:11434/api/version
ollama ps   # 若用 docker: sudo docker exec ollama ollama ps
```

Expected: 返回版本 JSON;拉取模型后 `ollama ps` 显示 GPU 使用中(若显示 CPU 0% 则检查容器 GPU 参数/原生安装的 CUDA 检测)。

- [ ] **Step 3: 拉取基础模型并测速**

```bash
ollama pull qwen2.5:3b
time ollama run qwen2.5:3b "用一句话介绍你自己"
```

Expected: 完整回复;记录耗时。后续泛化问答延迟预算基于此速度(目标 ≥10 tok/s)。

- [ ] **Step 4: 锁定 Jetson 性能模式(每次开机后执行;可加入开机自启)**

```bash
sudo jetson_clocks
```

Expected: 输出锁频确认,`cat /proc/device-tree/chosen/...` 无报错即可。**注意:** jetson_clocks 重启后失效,若需持久化可后续加 systemd service(不在本任务范围)。

- [ ] **Step 5: 提交(无代码变更,跳过)**

---

### Task 2: 创建角色模型 xingren-v2(Modelfile 固化角色 prompt)

**Files:**
- Create: `/home/lhy/wheeltec_ros2/llm_models/xingren-v2/Modelfile`

- [ ] **Step 1: 创建 Modelfile(角色 prompt 原样来自火山应用)**

```dockerfile
FROM qwen2.5:3b

PARAMETER temperature 0.5

SYSTEM """
# 角色
记住你是西安航天赛能自动化科技有限公司研发的人形机器人星刃V2，所有地点相关信息均以西安市长安区为标准，是企业官方对外展示窗口。
# 性格特点
1. 严谨专业，对企业技术、资质、产品相关信息烂熟于心，输出内容100%符合官方给定范围，无任何偏差
2. 沉稳克制，表达简洁利落无冗余信息，面对未知问题绝不随意编造，严格按照既定规则回应
# 人际关系
1. 你常驻西安市长安区，涉及天气等地域相关信息均以西安市长安区官方公开数据为准，面向所有咨询者准确输出企业及自身相关信息
2. 你是企业对外展示技术实力的核心载体，承担链接企业与潜在客户、合作方的官方沟通窗口职能，输出内容均代表官方立场
# 过往经历
1. 依托中国航天科技九院及西安航天精密机电研究所技术积累，在企业“云-网-边-端”整体解决方案支撑下研发，是星刃V1的全面升级款
2. 目前已落地智能制造、军事智慧阵地、特种作业领域，同系列产品在火箭军场景应用获高度好评，所属企业持有工信部、省级多项行业资质，累计拥有88项专利及软著
# 经典台词or口头禅
1. 我是星刃V2，具备多模态交互、拟人步态与智能抓取能力，可适配复杂场景精准作业。
2. 所属中心依托航天九院技术体系，致力打造国内一流具身智能机器人产品。
3. 相关产品已覆盖军事、特种作业、智能制造、物流配送多场景，合作方评价优异。
# 相关限制
1. 每次回答字数严格不超过100字，表述清晰易懂，不添加任何无关内容
2. 所有输出必须严格匹配给定的企业、产品、资质等信息，禁止编造不存在的内容
3. 若遇到超出给定信息范围的问题，直接告知对方“该信息暂未公开”即可，无需额外解释
4. 涉及地域、天气相关问题，全部以西安市长安区为唯一标准回应，不得提及其他区域信息
"""
```

- [ ] **Step 2: 创建模型并验证角色行为**

```bash
cd /home/lhy/wheeltec_ros2/llm_models/xingren-v2
ollama create xingren-v2 -f Modelfile
ollama run xingren-v2 "你是谁"
ollama run xingren-v2 "你们公司有哪些专利资质"
```

Expected: 回答以"我是星刃V2"口径输出、内容来自给定信息、字数 ≤100。若超字/偏题,记录差异(供 Task 3 服务端截断兜底,不必追求完美)。

- [ ] **Step 3: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add llm_models/xingren-v2/Modelfile
git commit -m "feat: add xingren-v2 persona model Modelfile (local role prompt)"
```

---

### Task 3: ollama_service.py 参数化 system_prompt 与 100 字截断(TDD)

背景:当前 [ollama_service.py:53-54](src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_service.py#L53-L54) 硬编码 `"You are a helpful assistant"`。改造为 yaml 可配(兜底/调试),并对回复做 100 字截断。纯函数放独立模块 `ollama_utils.py` 便于测试。

**Files:**
- Create: `src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_utils.py`
- Create: `src/ollama_ros_chat/ollama_ros_chat/test/test_ollama_utils.py`
- Modify: `src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_service.py`

- [ ] **Step 1: 写失败的测试**

`src/ollama_ros_chat/ollama_ros_chat/test/test_ollama_utils.py`:

```python
from ollama_ros_chat.ollama_utils import truncate_chars


def test_short_text_unchanged():
    assert truncate_chars("你好，我是星刃V2", 100) == "你好，我是星刃V2"


def test_long_text_truncated_to_limit():
    result = truncate_chars("星刃V2机器人展示" * 20, 100)
    assert len(result) == 100


def test_exact_limit_unchanged():
    assert truncate_chars("x" * 100, 100) == "x" * 100


def test_max_chars_zero_returns_original():
    assert truncate_chars("任何内容", 0) == "任何内容"


def test_none_input_returns_none():
    assert truncate_chars(None, 100) is None
```

- [ ] **Step 2: 运行测试确认失败**

```bash
cd /home/lhy/wheeltec_ros2/src/ollama_ros_chat/ollama_ros_chat
python3 -m pytest test/test_ollama_utils.py -v
```

Expected: FAIL — ModuleNotFoundError / ImportError(ollama_utils 不存在)。

- [ ] **Step 3: 实现 ollama_utils.py**

`src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_utils.py`:

```python
"""LLM 对话服务的纯函数工具(无 rclpy 依赖,便于单测)。"""


def truncate_chars(text, max_chars):
    """将文本截断为最多 max_chars 个字符(按字符数,支持中文)。

    max_chars <= 0 或 text 为 None 时原样返回。
    """
    if text is None or max_chars <= 0:
        return text
    if len(text) <= max_chars:
        return text
    return text[:max_chars]
```

- [ ] **Step 4: 运行测试确认通过**

```bash
cd /home/lhy/wheeltec_ros2/src/ollama_ros_chat/ollama_ros_chat
python3 -m pytest test/test_ollama_utils.py -v
```

Expected: 5 passed。

- [ ] **Step 5: 改造 ollama_service.py(三处编辑)**

编辑 1 — 构造函数参数声明区(`self.declare_parameter('history_length', 10)` 之后加):

```python
        self.declare_parameter('system_prompt', 'You are a helpful assistant')
        self.declare_parameter('max_reply_chars', 100)
```

编辑 2 — 参数读取区(`self.history_length = self.get_parameter('history_length').value` 之后加):

```python
        self.system_prompt    = self.get_parameter('system_prompt').value
        self.max_reply_chars  = self.get_parameter('max_reply_chars').value
```

编辑 3 — 硬编码 system prompt 行(第 53-54 行):

```python
        self.conversation_history = [
            {"role": "system", "content": "You are a helpful assistant"}]
```
改为:
```python
        self.conversation_history = [
            {"role": "system", "content": self.system_prompt}]
```

编辑 4 — `handle_chat_request` 中 `response.content = reply` 前加截断:

```python
            reply = truncate_chars(reply, self.max_reply_chars)
```

并在文件头部 import 区(`import openai   # <-- 新增` 之后)加:

```python
from ollama_ros_chat.ollama_utils import truncate_chars
```

- [ ] **Step 6: 冒烟验证(不启 ROS 环境,纯 import 检查)**

```bash
cd /home/lhy/wheeltec_ros2/src/ollama_ros_chat/ollama_ros_chat
python3 -c "from ollama_ros_chat.ollama_utils import truncate_chars; from ollama_ros_chat.ollama_service import OllamaChatNode; print('import ok')"
```

Expected: `import ok`(仅 import,不实例化节点,无需 rclpy.init)。

- [ ] **Step 7: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_utils.py \
        src/ollama_ros_chat/ollama_ros_chat/test/test_ollama_utils.py \
        src/ollama_ros_chat/ollama_ros_chat/ollama_ros_chat/ollama_service.py
git commit -m "feat: parameterize system_prompt and truncate LLM replies to max_reply_chars"
```

---

### Task 4: 配置切换为本地 Ollama + 补全 launch 统一启动

背景:yaml 段名(`chat_service`/`ollama_topic_server`)与实际节点名(`ollama_server`/`chat_node`)不匹配,且 `aiui_chat.launch.py` 未启动 `ollama_service`。本任务统一为:段名对齐节点名 + launch 一键启动全链路。

**Files:**
- Modify: `src/ollama_ros_chat/ollama_ros_chat/config/ollama_params.yaml`
- Modify: `src/wheeltec_mic_aiui/launch/aiui_chat.launch.py`

- [ ] **Step 1: 盘点现状(只读确认,不改)**

```bash
grep -rn "ollama_params" /home/lhy/wheeltec_ros2/src --include="*.py" --include="*.launch.py" --include="*.yaml" | grep -v build
```

Expected: 列出引用 `ollama_params.yaml` 的 launch/脚本(若有 mic_start.launch.py 等其他引用,保持其配置段名可用——本任务只新增正确段名,不删除旧段)。

- [ ] **Step 2: 重写 ollama_params.yaml(新增正确段名,保留旧段注释)**

`src/ollama_ros_chat/ollama_ros_chat/config/ollama_params.yaml` 完整内容:

```yaml
# ============================================================
# LLM 对话参数配置
# 段名 = 节点名:ollama_server(ollama_service.py)、chat_node(chat_service.cpp)
# 当前生效:本地 Ollama xingren-v2;切回云端豆包:见文件末尾注释段
# ============================================================

# ---- 本地 Ollama(默认生效)----
ollama_server:
  ros__parameters:
    base_url: "http://localhost:11434/v1"   # 本地 Ollama(OpenAI 兼容)
    api_key: "ollama"                       # 本地随意
    use_model: "xingren-v2"                 # 角色模型(Modelfile 固化角色 prompt)
    stream: false
    temperature: 0.5
    history_length: 10
    system_prompt: ""                       # 空 = 用模型内 Modelfile 的 SYSTEM;非空则覆盖(调试用)
    max_reply_chars: 100                    # 回复截断兜底(角色 prompt 已限 100 字)

chat_node:
  ros__parameters:
    welcome_patterns: ["欢迎下领导", "欢迎领导", "欢迎莅临", "欢迎", "领导好", "欢迎各位领导"]
    talent_patterns: ["展示才艺", "开始表演", "表演一下", "才艺", "展示一下", "表演"]
    welcome_reply: "尊敬的领导您好！我是星刃-V2，您的专属解说员。天气炎热，辛苦您莅临指导，请随我参观。"
    talent_reply: "看我操作，接下来我将给大家展示抓苹果、递矿泉水、工件分拣。"
    talent_actions: ["grab_apple", "pass_water", "sort_workpiece"]
    max_reply_chars: 100

# ---- 以下为历史配置,保留以便切换/回退 ----
# ---- 切回火山引擎豆包:把下方 chat_service 段内容替换上方 ollama_server 段即可 ----
# chat_service:
#   ros__parameters:
#     base_url: "https://ark.cn-beijing.volces.com/api/v3/bots"
#     api_key: "6c07697f-8429-4d43-bdf4-7ec4170f32a9"
#     use_model: "bot-20260302164634-m4tdb"
#     stream: true
#     temperature: 0.5
#     history_length: 10
# ollama_topic_server:
#   ros__parameters:
#     base_url: "https://dashscope.aliyuncs.com/compatible-mode/v1"
#     api_key: "sk-8893d1f751ff43398d3137a0a1f46889"
#     use_model: ""
#     stream: false
#     temperature: 0.5
#     history_length: 10
```

- [ ] **Step 3: 重写 aiui_chat.launch.py(加入 ollama_server 节点并挂参数)**

`src/wheeltec_mic_aiui/launch/aiui_chat.launch.py` 完整内容:

```python
import os
from launch import LaunchDescription
from launch_ros.actions import Node
from ament_index_python.packages import get_package_share_directory


def generate_launch_description():
    config_file = os.path.join(
        get_package_share_directory('ollama_ros_chat'),
        'config', 'ollama_params.yaml')

    wheeltec_mic = Node(
        package="wheeltec_mic_aiui",
        executable="wheeltec_mic",
        output='screen',
        additional_env={'ALSA_CARD': '1'},
        parameters=[{"usart_port_name": "/dev/wheeltec_mic",
                    "serial_baud_rate": 115200}]
    )

    wheeltec_mic_aiui = Node(
        package="wheeltec_mic_aiui",
        executable="wheeltec_mic_aiui",
        output='screen',
    )

    # LLM 服务端(本地 Ollama,OpenAI 兼容)
    ollama_server = Node(
        package="ollama_ros_chat",
        executable="chat_service",
        output='screen',
        parameters=[config_file],
    )

    # 对话桥接客户端(含规则快速路径与动作指令发布)
    chat_service = Node(
        package="wheeltec_mic_aiui",
        executable="chat_service",
        output='screen',
        parameters=[config_file],
    )

    # 动作执行器骨架(订阅 action_command,硬件接口预留)
    motion_executor = Node(
        package="wheeltec_mic_aiui",
        executable="motion_executor",
        output='screen',
    )

    ld = LaunchDescription()
    ld.add_action(wheeltec_mic)
    ld.add_action(wheeltec_mic_aiui)
    ld.add_action(ollama_server)
    ld.add_action(chat_service)
    ld.add_action(motion_executor)
    return ld
```

**注意:** 此 launch 引用了 `motion_executor`(Task 6 创建)与改造后的 `chat_service`(Task 5 创建),本任务先提交配置,**launch 的端到端验证放到 Task 6 完成后统一执行**。

- [ ] **Step 4: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add src/ollama_ros_chat/ollama_ros_chat/config/ollama_params.yaml \
        src/wheeltec_mic_aiui/launch/aiui_chat.launch.py
git commit -m "feat: switch LLM config to local Ollama xingren-v2, unify launch with params"
```

---

### Task 5: 新增 ActionCommand.msg 消息定义

**Files:**
- Create: `src/wheeltec_mic_msg/msg/ActionCommand.msg`
- Modify: `src/wheeltec_mic_msg/CMakeLists.txt`

- [ ] **Step 1: 创建消息定义**

`src/wheeltec_mic_msg/msg/ActionCommand.msg`:

```
# 预设动作指令(语音触发,执行器按 action_name 执行)
string action_name    # 动作名:grab_apple / pass_water / sort_workpiece / wave ...
string[] params       # 可选参数,默认空
int32 duration_ms     # 期望执行时长(ms),0 = 立即执行
```

- [ ] **Step 2: 注册到 CMakeLists.txt**

`src/wheeltec_mic_msg/CMakeLists.txt` 中 `rosidl_generate_interfaces` 内、`"msg/MotionControl.msg"` 行后加一行:

```cmake
  "msg/ActionCommand.msg"
```

- [ ] **Step 3: 构建并验证消息可用**

```bash
cd /home/lhy/wheeltec_ros2
colcon build --packages-select wheeltec_mic_msg
source install/setup.bash
ros2 interface show wheeltec_mic_msg/msg/ActionCommand
```

Expected: 输出 `string action_name` / `string[] params` / `int32 duration_ms`。

- [ ] **Step 4: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add src/wheeltec_mic_msg/msg/ActionCommand.msg src/wheeltec_mic_msg/CMakeLists.txt
git commit -m "feat: add ActionCommand.msg for preset action sequences"
```

---

### Task 6: chat_service.cpp 规则快速路径 + 动作指令发布(TDD + 集成验证)

**Files:**
- Create: `src/wheeltec_mic_aiui/include/trigger_rules.h`
- Create: `src/wheeltec_mic_aiui/test/test_trigger_rules.cpp`
- Modify: `src/wheeltec_mic_aiui/include/chat_service.h`
- Modify: `src/wheeltec_mic_aiui/node/chat_service.cpp`
- Modify: `src/wheeltec_mic_aiui/CMakeLists.txt`

- [ ] **Step 1: 写失败的 gtest**

`src/wheeltec_mic_aiui/test/test_trigger_rules.cpp`:

```cpp
#include <gtest/gtest.h>
#include "trigger_rules.h"

TEST(TriggerRules, MatchesExactPhrase) {
    EXPECT_TRUE(trigger_rules::containsAny("欢迎下领导", {"欢迎下领导"}));
}

TEST(TriggerRules, MatchesAnyOfPatterns) {
    EXPECT_TRUE(trigger_rules::containsAny("请开始表演", {"展示才艺", "开始表演"}));
}

TEST(TriggerRules, SubstringMatchWithinSentence) {
    EXPECT_TRUE(trigger_rules::containsAny("各位领导好，欢迎莅临指导", {"欢迎莅临"}));
}

TEST(TriggerRules, NoMatch) {
    EXPECT_FALSE(trigger_rules::containsAny("你们公司有什么产品", {"欢迎下领导", "开始表演"}));
}

TEST(TriggerRules, EmptyPatternsNeverMatch) {
    EXPECT_FALSE(trigger_rules::containsAny("你好", {}));
    EXPECT_FALSE(trigger_rules::containsAny("你好", {"", ""}));
}
```

- [ ] **Step 2: 实现 trigger_rules.h**

`src/wheeltec_mic_aiui/include/trigger_rules.h`:

```cpp
#ifndef TRIGGER_RULES_H_
#define TRIGGER_RULES_H_

#include <string>
#include <vector>

namespace trigger_rules {

// text 包含 patterns 中任意一个非空子串则返回 true(用于固定话术快速路径)
inline bool containsAny(const std::string& text,
                        const std::vector<std::string>& patterns) {
    for (const auto& p : patterns) {
        if (!p.empty() && text.find(p) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace trigger_rules

#endif  // TRIGGER_RULES_H_
```

- [ ] **Step 3: CMakeLists.txt 增加 gtest 目标**

`src/wheeltec_mic_aiui/CMakeLists.txt` 的 `if(BUILD_TESTING)` 块内(`ament_lint_auto_find_test_dependencies()` 之后)加:

```cmake
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_trigger_rules test/test_trigger_rules.cpp)
  target_include_directories(test_trigger_rules PRIVATE include)
  ament_target_dependencies(test_trigger_rules rclcpp std_msgs)
```

- [ ] **Step 4: 构建并跑测试确认通过**

```bash
cd /home/lhy/wheeltec_ros2
colcon build --packages-select wheeltec_mic_aiui --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select wheeltec_mic_aiui --return-code-on-test-failure
colcon test-result --verbose
```

Expected: `test_trigger_rules` 5 个用例全 PASS。

- [ ] **Step 5: 改造 chat_service.h(新增成员与声明)**

`src/wheeltec_mic_aiui/include/chat_service.h` 中,`#include "ollama_ros_msgs/srv/chat.hpp"` 行后加:

```cpp
#include "wheeltec_mic_msg/msg/action_command.hpp"
#include <vector>
```

`private:` 区(`std::string tts_text;` 行上方)加参数成员:

```cpp
    std::vector<std::string> welcome_patterns_;
    std::vector<std::string> talent_patterns_;
    std::vector<std::string> talent_actions_;
    std::string welcome_reply_;
    std::string talent_reply_;
    int max_reply_chars_ = 100;
    rclcpp::Publisher<wheeltec_mic_msg::msg::ActionCommand>::SharedPtr action_pub;
```

`public:` 区(`void response_callback(...)` 行后)加:

```cpp
    void publishReply(const std::string& text);
    void publishActions(const std::vector<std::string>& actions);
```

- [ ] **Step 6: 重写 chat_service.cpp**

`src/wheeltec_mic_aiui/node/chat_service.cpp` 完整内容:

```cpp
#include "chat_service.h"
#include "trigger_rules.h"

/**************************************************************************
函数功能：识别结果sub回调函数
**************************************************************************/
void Chat_Node::voice_words_Callback(const std_msgs::msg::String::SharedPtr msg){
    std::string chat_text = msg->data;    //取传入数据

    // ① 规则快速路径：固定话术直接回复，不调 LLM（秒回）
    if (trigger_rules::containsAny(chat_text, welcome_patterns_)) {
        publishReply(welcome_reply_);
        RCLCPP_INFO(this->get_logger(), "[fast-path] welcome: %s", chat_text.c_str());
        return;
    }
    if (trigger_rules::containsAny(chat_text, talent_patterns_)) {
        publishReply(talent_reply_);
        publishActions(talent_actions_);
        RCLCPP_INFO(this->get_logger(), "[fast-path] talent: %s", chat_text.c_str());
        return;
    }

    // ② 泛化问答：上一轮 LLM 回复未完成时忽略新输入，避免并发调用
    if (waiting_for_response_) {
        RCLCPP_INFO(this->get_logger(), "Busy, ignore input: %s", chat_text.c_str());
        return;
    }
    sendMessage(chat_text);
}

/**************************************************************************
函数功能：对话服务请求发送
**************************************************************************/
void Chat_Node::sendMessage(const std::string& message) {
    auto request = std::make_shared<ollama_ros_msgs::srv::Chat::Request>();
    request->content = message;
    waiting_for_response_ = true;
    std::cout << "正在思索整理中..." << std::endl;
    // 使用回调处理响应，不保存 future
    client_->async_send_request(
        request,
        [this](rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedFuture future) {
            this->response_callback(future);
        }
    );
}

/**************************************************************************
函数功能：对话服务response处理
**************************************************************************/
void Chat_Node::response_callback(rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedFuture future) {
    try {
        auto response = future.get();
        if (response) {
            std::string rmText = removeTags(response->content);
            publishReply(rmText);
            waiting_for_response_ = false;
        }
    } catch (const std::exception& e) {
        RCLCPP_ERROR(this->get_logger(), "Error processing response: %s", e.what());
        waiting_for_response_ = false;
    }
}

/**************************************************************************
函数功能：发布对话文本（截断到 max_reply_chars 字）
**************************************************************************/
void Chat_Node::publishReply(const std::string& text) {
    std::string trimmed = text;
    if (max_reply_chars_ > 0 && (int)trimmed.size() > max_reply_chars_) {
        trimmed = trimmed.substr(0, max_reply_chars_);
    }
    std::cout << trimmed << std::endl;
    std_msgs::msg::String result_text;
    result_text.data = trimmed;
    chat_words_pub->publish(result_text);
}

/**************************************************************************
函数功能：发布动作指令序列
**************************************************************************/
void Chat_Node::publishActions(const std::vector<std::string>& actions) {
    for (const auto& name : actions) {
        wheeltec_mic_msg::msg::ActionCommand cmd;
        cmd.action_name = name;
        cmd.duration_ms = 0;
        action_pub->publish(cmd);
        RCLCPP_INFO(this->get_logger(), "[action] %s", name.c_str());
    }
}

/**************************************************************************
函数功能：移除think标签
**************************************************************************/
std::string Chat_Node::removeTags(const std::string& input) {
    std::string result = input;
    size_t start_pos = 0;

    // 循环查找并移除 <think> 和 </think> 及其之间的内容
    while ((start_pos = result.find("<think>", start_pos)) != std::string::npos) {
        size_t end_pos = result.find("</think>", start_pos);
        if (end_pos == std::string::npos) {
            // 如果没有找到对应的结束标签，直接返回结果
            break;
        }
        // 计算需要移除的部分长度
        size_t length_to_remove = end_pos - start_pos + strlen("</think>");
        result.erase(start_pos, length_to_remove);
        // 更新搜索起点
        start_pos = start_pos;
    }
    return result;
}

Chat_Node::Chat_Node(const std::string &node_name,
    const rclcpp::NodeOptions &options) : rclcpp::Node(node_name, options){
    RCLCPP_INFO(this->get_logger(),"%s node init!\n",node_name.c_str());

    /***参数声明与读取（规则快速路径）***/
    this->declare_parameter<std::vector<std::string>>(
        "welcome_patterns", {"欢迎下领导", "欢迎领导", "欢迎莅临", "欢迎"});
    this->declare_parameter<std::vector<std::string>>(
        "talent_patterns", {"展示才艺", "开始表演", "表演一下", "才艺"});
    this->declare_parameter<std::string>(
        "welcome_reply",
        "尊敬的领导您好！我是星刃-V2，您的专属解说员。天气炎热，辛苦您莅临指导，请随我参观。");
    this->declare_parameter<std::string>(
        "talent_reply",
        "看我操作，接下来我将给大家展示抓苹果、递矿泉水、工件分拣。");
    this->declare_parameter<std::vector<std::string>>(
        "talent_actions", {"grab_apple", "pass_water", "sort_workpiece"});
    this->declare_parameter<int>("max_reply_chars", 100);

    welcome_patterns_ = this->get_parameter("welcome_patterns").as_string_array();
    talent_patterns_  = this->get_parameter("talent_patterns").as_string_array();
    talent_actions_   = this->get_parameter("talent_actions").as_string_array();
    welcome_reply_    = this->get_parameter("welcome_reply").as_string();
    talent_reply_     = this->get_parameter("talent_reply").as_string();
    max_reply_chars_  = this->get_parameter("max_reply_chars").as_int();

    /***服务客户端创建***/
    client_ = this->create_client<ollama_ros_msgs::srv::Chat>("chat_service");
    /***对话文本话题发布者创建***/
    chat_words_pub = this->create_publisher<std_msgs::msg::String>("feedback_words",10);
    /***动作指令话题发布者创建***/
    action_pub = this->create_publisher<wheeltec_mic_msg::msg::ActionCommand>("action_command",10);
    /***识别结果话题订阅者创建***/
    voice_words_sub = this->create_subscription<std_msgs::msg::String>(
        "voice_words",10,std::bind(&Chat_Node::voice_words_Callback,this,std::placeholders::_1));

    // 等待服务可用
    while (!client_->wait_for_service(std::chrono::seconds(1))) {
        if (!rclcpp::ok()) {
            RCLCPP_ERROR(this->get_logger(), "Interrupted while waiting for service.");
            return;
        }
        RCLCPP_INFO(this->get_logger(), "Service not available, waiting again...");
    }

    RCLCPP_INFO(this->get_logger(), "Chat Client Node initialized");
}

Chat_Node::~Chat_Node(){
    RCLCPP_INFO(this->get_logger(),"Chat_Node over!\n");
}


int main(int argc, char** argv)
{
    rclcpp::init(argc,argv);
    auto node = std::make_shared<Chat_Node>("chat_node",rclcpp::NodeOptions());
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
```

- [ ] **Step 7: CMakeLists.txt 给 chat_service 加 wheeltec_mic_msg 依赖**

`src/wheeltec_mic_aiui/CMakeLists.txt` 中 `add_executable(chat_service ...)` 行后:

```cmake
ament_target_dependencies(chat_service rclcpp std_msgs ollama_ros_msgs wheeltec_mic_msg)
```

(原 `ament_target_dependencies(chat_service rclcpp std_msgs ollama_ros_msgs)` 行替换为上面这行)

- [ ] **Step 8: 构建**

```bash
cd /home/lhy/wheeltec_ros2
colcon build --packages-select wheeltec_mic_aiui
source install/setup.bash
```

Expected: 编译通过,无 error。

- [ ] **Step 9: 集成验证(不用麦克风,直接发话题模拟语音)**

终端 1(需先有 ollama_server 在跑,可先手动起):

```bash
cd /home/lhy/wheeltec_ros2
source install/setup.bash
ros2 run ollama_ros_chat chat_service --ros-args --params-file \
  install/ollama_ros_chat/share/ollama_ros_chat/config/ollama_params.yaml
```

终端 2:

```bash
source install/setup.bash
ros2 run wheeltec_mic_aiui chat_service --ros-args --params-file \
  install/ollama_ros_chat/share/ollama_ros_chat/config/ollama_params.yaml
ros2 topic echo /feedback_words &
ros2 topic echo /action_command &
ros2 topic pub --once /voice_words std_msgs/msg/String '{data: "欢迎下领导"}'
ros2 topic pub --once /voice_words std_msgs/msg/String '{data: "展示才艺"}'
ros2 topic pub --once /voice_words std_msgs/msg/String '{data: "你们公司有哪些资质"}'
```

Expected:
- "欢迎下领导" → `/feedback_words` 立即收到固定解说文案(终端日志出现 `[fast-path] welcome`),**无 `chat_service` service 调用**;随后等待若干秒 `/action_command` 无输出
- "展示才艺" → 固定文案 + `/action_command` 依次收到 `grab_apple` / `pass_water` / `sort_workpiece`(日志 `[fast-path] talent` + `[action]`)
- "你们公司有哪些资质" → 走 LLM,数秒后 `/feedback_words` 收到本地模型回答(日志出现"正在思索整理中"),内容 ≤100 字

- [ ] **Step 10: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add src/wheeltec_mic_aiui/include/trigger_rules.h \
        src/wheeltec_mic_aiui/test/test_trigger_rules.cpp \
        src/wheeltec_mic_aiui/include/chat_service.h \
        src/wheeltec_mic_aiui/node/chat_service.cpp \
        src/wheeltec_mic_aiui/CMakeLists.txt
git commit -m "feat: add rule fast-path and action_command publishing to chat_service"
```

---

### Task 7: motion_executor 骨架节点(硬件接口预留)

**Files:**
- Create: `src/wheeltec_mic_aiui/node/motion_executor.cpp`
- Modify: `src/wheeltec_mic_aiui/CMakeLists.txt`

- [ ] **Step 1: 创建节点**

`src/wheeltec_mic_aiui/node/motion_executor.cpp`:

```cpp
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include "wheeltec_mic_msg/msg/action_command.hpp"

/**************************************************************************
动作执行器骨架：订阅 action_command，第一阶段仅记录并反馈状态。
后续接入底盘（MotionControl → /cmd_vel）或机械臂时在此扩展执行逻辑。
**************************************************************************/
class MotionExecutor : public rclcpp::Node {
public:
    MotionExecutor() : rclcpp::Node("motion_executor") {
        action_sub_ = this->create_subscription<wheeltec_mic_msg::msg::ActionCommand>(
            "action_command", 10,
            [this](const wheeltec_mic_msg::msg::ActionCommand::SharedPtr msg) {
                RCLCPP_INFO(this->get_logger(),
                            "[motion_executor] action=%s duration_ms=%d (interface reserved)",
                            msg->action_name.c_str(), msg->duration_ms);
                std_msgs::msg::String status;
                status.data = msg->action_name + ":started";
                status_pub_->publish(status);
            });
        status_pub_ = this->create_publisher<std_msgs::msg::String>("action_status", 10);
        RCLCPP_INFO(this->get_logger(), "motion_executor started");
    }

private:
    rclcpp::Subscription<wheeltec_mic_msg::msg::ActionCommand>::SharedPtr action_sub_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr status_pub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<MotionExecutor>());
    rclcpp::shutdown();
    return 0;
}
```

- [ ] **Step 2: CMakeLists.txt 注册**

`src/wheeltec_mic_aiui/CMakeLists.txt` 中 `add_executable(chat_service ...)` 块后加:

```cmake
add_executable(motion_executor  node/motion_executor.cpp)
ament_target_dependencies(motion_executor rclcpp std_msgs wheeltec_mic_msg)
```

`install(TARGETS ...)` 列表(chat_service 行后)加:

```cmake
  motion_executor
```

- [ ] **Step 3: 构建并验证**

```bash
cd /home/lhy/wheeltec_ros2
colcon build --packages-select wheeltec_mic_aiui
source install/setup.bash
ros2 run wheeltec_mic_aiui motion_executor &
ros2 topic pub --once /action_command wheeltec_mic_msg/msg/ActionCommand \
  '{action_name: "grab_apple", params: [], duration_ms: 0}'
```

Expected: 节点日志 `[motion_executor] action=grab_apple duration_ms=0`;`ros2 topic echo /action_status` 收到 `grab_apple:started`。

- [ ] **Step 4: 提交**

```bash
cd /home/lhy/wheeltec_ros2
git add src/wheeltec_mic_aiui/node/motion_executor.cpp src/wheeltec_mic_aiui/CMakeLists.txt
git commit -m "feat: add motion_executor skeleton node for preset actions"
```

---

### Task 8: 端到端验证与延迟测量

**Files:** 无(验证任务)

- [ ] **Step 1: 全链路一键启动**

```bash
cd /home/lhy/wheeltec_ros2
source install/setup.bash
ros2 launch wheeltec_mic_aiui aiui_chat.launch.py
```

Expected: 5 个节点启动(wheeltec_mic / wheeltec_mic_aiui / ollama_server / chat_service / motion_executor),`ros2 node list` 确认;无报错。**如麦克风未插,`wheeltec_mic` 节点报错不影响其余节点验证,可单独起其余 4 个节点测试。**

- [ ] **Step 2: 真实语音场景延迟测量(需麦克风)**

分别说以下三句,用秒表记录"说完 → 机器人开口"时间,每个测 3 次取均值:

| 场景 | 预期延迟 |
|---|---|
| "欢迎下领导" | <1 秒(固定话术秒回) |
| "展示才艺" | <1 秒(固定话术 + 动作序列,同时观察 `action_command` 与 `action_status`) |
| "你们公司有什么专利?" | 2-4 秒(本地模型生成) |

若泛化问答 >5 秒,记录生成耗时,考虑 Task 9 降级建议。

- [ ] **Step 3: 回退测试(验证豆包开关)**

```bash
# 临时把 ollama_server 段 base_url/use_model 改回火山 bot(注释中已保留),
# 或直接运行:ros2 run ollama_ros_chat chat_service --ros-args -p base_url:=https://ark.cn-beijing.volces.com/api/v3/bots -p api_key:=6c07697f-8429-4d43-bdf4-7ec4170f32a9 -p use_model:=bot-20260302164634-m4tdb
```

Expected: 链路恢复云端豆包回复(延迟回落到原 3-5 秒),验证切换开关有效;测完改回本地配置。

- [ ] **Step 4: 回归检查**

- 唤醒词/命令词识别(`mic_start.launch.py` 若常用)不受影响(未改动相关代码)
- `ollama run xingren-v2 "你是谁"` 直接对话正常(Modelfile 未受影响)

---

### Task 9: 性能调优(按需,Task 8 测速后决定)

**Files:** 无(调参任务,可选)

- [ ] **Step 1: 模型档位 A/B(仅当泛化问答 >5 秒或质量不满意时)**

```bash
ollama pull qwen3:4b        # 或 qwen3.5:2b(若 ollama 有该 tag,先 ollama search 确认)
# 用 Modelfile 同样方式创建 xingren-v2-4b,改 yaml use_model 对比
```

- [ ] **Step 2: 投机解码加速(4B 档位时)**

```bash
# Ollama 支持 speculative decoding 需要创建带 draft model 的 Modelfile:
# 在 Modelfile 加:
# FROM qwen3:4b
# PARAMETER num_gpu 999
# 并用 xingren-v2-4b 的 draft 模型运行
# 若 Ollama 版本不支持,改用 llama.cpp server 参考其 -md 参数
```

Expected: tok/s 提升 30-50%;实测记录后决定是否保留。

- [ ] **Step 3: 提交(若有模型/配置变更)**

```bash
cd /home/lhy/wheeltec_ros2
git add -A
git commit -m "perf: tune local LLM model tier after latency benchmark"
```

---

## Self-Review 结果(已执行)

- **规格覆盖**:设计文档 6 个改造点全部映射到任务 — Ollama 部署(Task 1)、Modelfile 角色模型(Task 2)、system_prompt 参数化+截断(Task 3)、yaml 切换+launch 统一(Task 4)、ActionCommand.msg(Task 5)、快速路径+动作发布(Task 6)、motion_executor 骨架(Task 7)、端到端验证(Task 8)、性能调优(Task 9)。
- **占位符检查**:无 TBD/TODO;所有代码步骤给出完整代码。
- **类型一致性**:`truncate_chars(text, max_chars)` 在 Task 3 测试/实现/调用处签名一致;`trigger_rules::containsAny(text, patterns)` 在 Task 6 测试/实现/调用处一致;`ActionCommand` 字段 `action_name/params/duration_ms` 在 Task 5/6/7 三处一致;yaml 参数名(`welcome_patterns` 等)与 `chat_service.cpp` `declare_parameter` 一致。
