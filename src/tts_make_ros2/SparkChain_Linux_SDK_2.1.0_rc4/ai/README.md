# SparkChain Linux SDK — `ai` 目录能力说明

本文说明本仓库 `ai/` 下各示例对应的能力、依赖头文件、初始化方式及编译运行要点。示例代码中的 **APPID / APIKEY / APISECRET 及各类业务 Key 均为占位**，上线前请替换为你控制台中的真实凭证。

---

## 1. 通用说明

### 1.1 SDK 全局初始化

各能力在使用前均需先完成 SparkChain 全局初始化，典型写法如下（具体字段以各 Demo 源文件为准）：

- 使用 `SparkChainConfig::builder()` 配置 `appID`、`apiKey`、`apiSecret`、`workDir`、`logPath`、`logLevel`。
- 调用 `SparkChain::init(config)`，返回 `0` 表示成功。
- 进程退出前调用 `SparkChain::unInit()` 释放资源。

`workDir` 需指向**有读写权限**的目录，用于 SDK 运行期文件与日志。

### 1.2 头文件与动态库

- 公共头文件目录：`SparkChain_Linux_SDK_xxx/include/`
- 核心动态库：`libs/libSparkChain.so`
- 业务 API 头文件命名一般为 `sc_*.h`（如 `sc_asr.h`、`sc_tts.h`）。

### 1.3 编译示例

在对应子目录执行 `build.sh`（若存在），或自行使用 g++（C++11）：

```bash
g++ -std=c++11 -I ../../include ./你的Demo.cpp -o 你的可执行文件 -L../../libs -lSparkChain
```

若链接阶段提示缺少 `dlopen` / `pthread` 等符号，可追加：

```bash
-ldl -lpthread
```

（本仓库中 `ai/asr/build.sh` 已包含上述链接库。）

### 1.4 运行

将 `LD_LIBRARY_PATH` 指向 SDK 的 `libs` 目录后再运行可执行文件，例如：

```bash
export LD_LIBRARY_PATH=/path/to/SparkChain_Linux_SDK_xxx/libs:$LD_LIBRARY_PATH
./onlineAsr_demo
```

Demo 中音频、图片路径多为相对路径（如 `../../test_file/...`），请在**仓库根目录或说明的当前工作目录**下运行，或自行修改源码中的路径。

### 1.5 运行环境提示

`libSparkChain.so` 与当前系统的 **glibc / libstdc++** 版本需匹配。若在较旧系统上链接报 `__isoc23_*` 等未定义符号，请使用与库构建环境相近的 Linux 发行版，或向 SDK 提供方索取适配你系统的二进制。

---

## 2. 能力一览

| 子目录 | 能力简述 | 示例源文件 | 主要头文件 | build.sh |
|--------|----------|------------|------------|----------|
| `asr` | 在线语音识别（听写） | `onlineAsr.cpp` | `sparkchain.h`, `sc_asr.h` | 有 |
| `raasr` | 录音文件转写（长语音转写订单） | `RAAsr.cpp` | `sparkchain.h`, `sc_raAsr.h` | 有 |
| `rtasr` | 实时语音转写（流式） | `RTAsr.cpp` | `sparkchain.h`, `sc_rtasr.h` | 有 |
| `tts` | 在线语音合成 | `onlineTTS.cpp` | `sparkchain.h`, `sc_tts.h` | 有 |
| `itrans` | 在线文本翻译（ITS） | `itrans.cpp` | `sparkchain.h`, `sc_its.h` | 有 |
| `imageTrans` | 图片翻译 | `image_trans.cpp` | `sparkchain.h`, `sc_imageTrans.h` | 有 |
| `tableOCR` | 表格识别（图片 → 表格结构） | `toSample.cpp` | `sparkchain.h`, `sc_tableOCR.h` | 有 |
| `ist` | 转写任务链：上传音频 → 建任务 → 查询结果 | `istSample.cpp` | `sparkchain.h`, `sc_ist.h` | 无（见下文通用命令） |
| `feature` | 声纹特征：注册 / 更新 / 删除 | `featureSample.cpp` | `sparkchain.h`, `sc_feature.h` | 无 |
| `voiceClone` | 语音复刻（训练 + 克隆 TTS 等） | `vcSample.cpp` | `sparkchain.h`, `sc_vc.h` | 无 |

---

## 3. 各能力说明

### 3.1 在线语音识别 `asr/`

- **用途**：对 PCM 等音频做在线听写，结果通过 `ASRCallbacks::onResult` 回调返回。
- **Demo**：`onlineAsr.cpp`，菜单选择中文/英文等演示。
- **编译**：`asr/build.sh`，产物示例：`bin/onlineAsr_demo`（以脚本为准）。
- **注意**：按 Demo 配置准备测试音频路径；识别结束状态以回调中 `status` 为准。

### 3.2 文件转写 RAASR `raasr/`

- **用途**：对已录制的音频文件提交转写订单，异步回调返回订单状态与转写结果（原始 JSON 等需自行解析）。
- **Demo**：`RAAsr.cpp`。
- **额外配置**：源码中的 **`RAASRAPIKEY`** 需与讯飞控制台「录音文件转写」服务密钥一致（见文件内注释链接）。
- **编译**：`raasr/build.sh`。

### 3.3 实时转写 RTASR `rtasr/`

- **用途**：流式上传音频，实时返回转写（及可选翻译）结果。
- **Demo**：`RTAsr.cpp`。
- **额外配置**：**`RTASRAPIKEY`**（控制台实时语音转写服务 APIKey，见源码注释）。
- **编译**：`rtasr/build.sh`。

### 3.4 在线合成 TTS `tts/`

- **用途**：文本转语音，回调中接收音频流；Demo 中将 PCM 封装为 WAV 落盘。
- **Demo**：`onlineTTS.cpp`。
- **编译**：`tts/build.sh`。

### 3.5 在线翻译 `itrans/`

- **用途**：基于 `ITS` 的文本翻译，支持不同翻译引擎类型（Demo 中通过菜单选择讯飞/小牛等）。
- **Demo**：`itrans.cpp`。
- **编译**：`itrans/build.sh`。

### 3.6 图片翻译 `imageTrans/`

- **用途**：上传图片，返回翻译后的图片及块级文本对照等（详见 `ImageTransCallbacks` 回调字段）。
- **Demo**：`image_trans.cpp`，示例中设置源/目标语种、OCR 语言等。
- **编译**：`imageTrans/build.sh`。

### 3.7 表格识别 `tableOCR/`

- **用途**：对表格类图片做结构化识别，结果在回调中按表输出。
- **Demo**：`toSample.cpp`，使用 `TableOCR::arun` 传入图片二进制与格式（如 `jpg`）。
- **额外配置**：Demo 中含 **`RTASRAPIKEY`** 等与控制台相关的占位，请按文件注释替换。
- **编译**：`tableOCR/build.sh`。

### 3.8 IST 转写链路 `ist/`

- **用途**：**上传音频 → 获得 URL → 创建转写任务 → 多次查询任务状态与结果**。
- **主要类**：`IST`，回调 `ISTCallbacks`（`onResult` 中根据 `result->key()` 区分 `completeUpload`、`createTask`、`queryTask` 等阶段）。
- **Demo**：`istSample.cpp`，**菜单交互、不主动轮询**：由用户多次选择「查询」；若任务状态仍为进行中，回调会提示稍后再查。
- **编译示例**（在 `ai/ist` 目录）：

```bash
g++ -std=c++11 -I ../../include ./istSample.cpp -o ist_demo -L../../libs -lSparkChain -ldl -lpthread
```

### 3.9 声纹特征 `feature/`

- **用途**：声纹注册、更新、删除（`Feature::featureRegister` / `featureUpdate` / `featureDelete`）。
- **Demo**：`featureSample.cpp`，菜单选择操作；默认 PCM 路径与 UID 可在源码顶部修改。
- **编译示例**：

```bash
g++ -std=c++11 -I ../../include ./featureSample.cpp -o feature_demo -L../../libs -lSparkChain -ldl -lpthread
```

### 3.10 语音复刻 `voiceClone/`

- **用途**：一句话复刻相关流程：Token、训练文本、任务创建、音频提交、训练进度、克隆合成等（见 `sc_vc.h` 中 `VC` 接口）。
- **Demo**：`vcSample.cpp`，**菜单分步调用**；流程提示见程序内打印（如先 1 再 2 …，或 URL/本地 wav 分支）。
- **编译示例**：

```bash
g++ -std=c++11 -I ../../include ./vcSample.cpp -o vc_demo -L../../libs -lSparkChain -ldl -lpthread
```

---

## 4. 集成到自己工程时的建议

1. **只初始化一次** `SparkChain::init`，多能力共用同一配置即可（除非官方文档要求隔离）。
2. **回调内勿做长时间阻塞**，避免卡住 SDK 内部线程；需要落盘或 UI 更新可投递到你自己的队列。
3. **敏感信息**不要写死在仓库中，建议使用配置文件或环境变量注入后再编译/启动。
4. 对接前请结合 **`include/sc_*.h`** 中接口注释与官方错误码说明做完整联调。

---

## 5. 文档与示例维护

各 Demo 为**最小可运行示例**，参数与路径以源码为准；若控制台能力或接口有升级，请以 SDK 包内最新头文件及讯飞开放平台文档为准，并同步修改本目录下的示例与本文描述。
