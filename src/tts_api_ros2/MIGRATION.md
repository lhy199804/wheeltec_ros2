# 讯飞在线语音合成 SDK 迁移至 API 方案记录

## 1. 背景与问题

原 `tts_api_ros2` 功能包使用科大讯飞 SparkChain Linux SDK（`SparkChain_Linux_SDK_2.1.0_rc4/`）进行在线语音合成：

- C++ 节点 `tts_make.cpp` 使用 MSC 离线 SDK 合成 WAV。
- PyQt5 GUI `scripts/tts_gui.py` 调用 SparkChain C++ CLI 完成在线合成。

该方案在 x86 电脑上可正常运行，但移植到 Jetson Orin（ARM 平台）时，因 `libSparkChain.so` / `libmsc.so` 等动态库没有 ARM 版本，出现平台不兼容错误。讯飞客服建议使用**在线语音合成 API**（WebSocket）替代 SDK。

## 2. 目标

将功能包改造为**纯 Python 实现**，完全移除平台相关的 C++/SDK 依赖，使其可在 Jetson Orin 等 ARM 设备上运行，同时保留原有的使用习惯：

- 参数驱动的单次合成 ROS2 节点。
- PyQt5 控制台 GUI。
- 输出标准 WAV 音频文件。

## 3. 技术选型

用户提供两个 Python API demo：

| Demo | 特点 | 结论 |
|------|------|------|
| `tts_ws_python3_demo/` | 基于 `websocket-client` 手动实现 WebSocket、鉴权、接收 | 依赖少，但需自行封装 |
| `websdk-python-demo-main/` | 基于讯飞官方 `xfyunsdkspeech.TtsClient` | 封装完善，直接使用 |

最终采用 **`xfyunsdkspeech.TtsClient`**，原因：

- 官方 SDK 已封装鉴权、WebSocket、错误处理。
- API 与 SDK 凭证（APPID / APIKey / APISecret）一致，可直接复用。
- 提供流式 `stream(text)` 接口，便于改造为 ROS2 节点。

## 4. 最终架构

```
tts_api_ros2/
├── package.xml                 # ament_python，包名 tts_api
├── setup.py / setup.cfg        # rclpy 入口点
├── requirements.txt            # Python 依赖
├── config/tts_params.yaml      # 参数配置，含 api_key / api_secret
├── launch/tts_make.launch.py   # 启动 Python 节点
├── scripts/tts_gui.py          # PyQt5 GUI，直接调用合成函数
└── tts_api/                    # Python 包
    ├── __init__.py
    ├── tts_node.py             # ROS2 节点
    ├── synthesizer.py          # 封装 TtsClient + WAV 写入
    └── wav_utils.py            # WAV 头构造
```

### 数据流

1. 启动：`ros2 run tts_api tts_node --ros-args --params-file config/tts_params.yaml -p tts_text:="你好"
2. `tts_node.py` 读取参数。
3. 调用 `synthesizer.synthesize_to_file(...)`。
4. `synthesizer.py` 构造 `TtsClient`（`aue="raw"`，返回 PCM）。
5. 调用 `client.stream(text)` 逐块接收 `{"audio": "base64...", "status": 2, "ced": ...}`。
6. PCM 数据拼接后由 `wav_utils.write_wav()` 写入 WAV。
7. 节点打印文件路径并退出。

GUI 在子线程中直接调用 `synthesize_to_file(...)`，成功后使用 `pygame` 播放 WAV。

## 5. 迁移过程

### 5.1 代码改造

1. **创建 Python 核心模块**
   - `tts_api/wav_utils.py`：使用标准库 `wave` 写入 WAV 头。
   - `tts_api/synthesizer.py`：封装 `xfyunsdkspeech.TtsClient`，处理 base64 解码、文本长度检查、目录创建。
   - `tts_api/tts_node.py`：rclpy 参数驱动节点，解析参数并调用 synthesizer。

2. **修改 ROS2 包配置**
   - `package.xml`：`ament_cmake` → `ament_python`，包名由 `tts` 改为 `tts_api`。
   - 新增 `setup.py`、`setup.cfg`、`resource/tts_api`。
   - `launch/tts_make.launch.py`：改为启动 `tts_api` 包。

3. **修改参数与 GUI**
   - `config/tts_params.yaml`：新增 `api_key`、`api_secret`。
   - `scripts/tts_gui.py`：
     - 删除 SparkChain SDK 路径、`LD_LIBRARY_PATH`、`subprocess.run` CLI 调用。
     - 配置文件字段从 `sparkchain_appid/api_key/api_secret` 迁移到 `appid/api_key/api_secret`。
     - 移除离线引擎选项，仅保留在线合成。
     - 直接 `from tts_api.synthesizer import synthesize_to_file` 调用。

4. **清理旧文件**
   - 删除 `CMakeLists.txt`、`src/tts_make.cpp`、`include/`、`libs/`、`SparkChain_Linux_SDK_2.1.0_rc4/`、残留 `msc/`。

### 5.2 包名调整

原 `src/tts_api_ros2/` 与 `src/tts_make_ros2/` 包名均为 `tts`，导致 `colcon build` 报重复包名错误。按用户要求，将改造后的新包包名改为 `tts_api`，启动命令相应变为：

```bash
ros2 run tts_api tts_node
ros2 launch tts_api tts_make.launch.py
```

### 5.3 API 返回值适配

初期按官方文档假设流式返回的 chunk 为 `{code, message, data: {audio, status}}`，但实际 `xfyunsdkspeech.TtsClient.stream()` 返回的 chunk 直接为 `{audio, status, ced}`。已调整 `synthesizer.py` 直接读取 `chunk["audio"]`。

## 6. 验证结果

### 6.1 构建

```bash
cd /home/lhy/fishbot
source /opt/ros/humble/setup.bash
source install/setup.bash
colcon build --packages-select tts_api
```

结果：`1 package finished`。

### 6.2 ROS2 节点

```bash
ros2 run tts_api tts_node --ros-args \
  --params-file src/tts_api_ros2/config/tts_params.yaml \
  -p tts_text:="欢迎使用机器人"
```

输出：

```
[INFO] [tts_node]: 开始合成：text='欢迎使用机器人', voice=xiaoyan, speed=50, volume=50, pitch=50
[INFO] [tts_node]: 合成完成：audio/2026-06-19_14:26:31.wav
```

生成文件：`/home/lhy/fishbot/src/tts_api_ros2/audio/2026-06-19_14:26:31.wav`

文件格式验证：`RIFF (little-endian) data, WAVE audio, Microsoft PCM, 16 bit, mono 16000 Hz`。

### 6.3 Launch 文件

```bash
ros2 launch tts_api tts_make.launch.py
```

成功启动并完成合成。

### 6.4 GUI

当前环境无图形界面，仅完成语法检查与模块导入验证：

```bash
python3 -m py_compile scripts/tts_gui.py
python3 -c "from tts_api.synthesizer import synthesize_to_file"
```

均通过。在带桌面的 Jetson 上运行 `python scripts/tts_gui.py` 即可。

## 7. 已知现象

- 合成完成后，SDK 会打印一条 WebSocket 关闭错误：
  ```
  WebSocket error: ... reason=server read msg timeout
  ```
  这是服务端在返回音频后主动关闭连接导致的，属于正常现象，不影响合成结果。

- `tts_params.yaml` 中保存了明文 API 凭证。如需多人协作或提交到 git，建议改用环境变量或 ROS2 参数覆盖方式传入。

## 8. 关键文件清单

| 文件 | 说明 |
|------|------|
| `tts_api/tts_node.py` | ROS2 参数驱动节点 |
| `tts_api/synthesizer.py` | 讯飞 API 调用与 WAV 保存 |
| `tts_api/wav_utils.py` | WAV 头写入 |
| `config/tts_params.yaml` | 参数配置 |
| `launch/tts_make.launch.py` | Launch 文件 |
| `scripts/tts_gui.py` | PyQt5 控制台 |
| `setup.py` / `setup.cfg` | ament_python 配置 |
| `requirements.txt` | 依赖清单 |

## 9. 后续建议

- 在 Jetson Orin 上验证 `xfyunsdkspeech` 及其依赖（如 `websocket-client`）可正常安装。
- 如需支持更长文本，可在 `synthesizer.py` 中增加自动分段与合并逻辑（每段不超过 8000 字节）。
- 可考虑将凭证从 YAML 文件迁移到环境变量，避免敏感信息入仓。
