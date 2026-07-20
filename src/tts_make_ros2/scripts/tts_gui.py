#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
TTS 导览语音控制台 - PyQt5 GUI
预合成音频播放 + 实时文本合成播放
"""

import sys
import os
import json
import subprocess
import glob
import threading
from datetime import datetime
from pathlib import Path

from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QGroupBox, QListWidget, QListWidgetItem, QPushButton, QTextEdit,
    QLabel, QComboBox, QSlider, QMessageBox, QSplitter, QStatusBar,
    QRadioButton, QDialog, QDialogButtonBox, QLineEdit, QFormLayout
)
from PyQt5.QtCore import Qt, QTimer, pyqtSignal, QObject
from PyQt5.QtGui import QFont, QIcon

import pygame

# ─── 配置常量 ───────────────────────────────────────────
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
CONFIG_FILE = os.path.join(SCRIPT_DIR, "tts_gui_config.json")
DEFAULT_AUDIO_DIR = os.path.join(SCRIPT_DIR, "..", "audio")
# 项目根目录，用于定位 config/bin/msc/ 资源文件和参数文件
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, ".."))
TTS_PARAMS_FILE = os.path.join(PROJECT_ROOT, "config", "tts_params.yaml")

# SparkChain 在线合成 SDK 路径
SPARKCHAIN_SDK_DIR = os.path.join(PROJECT_ROOT, "SparkChain_Linux_SDK_2.1.0_rc4")
SPARKCHAIN_LIBS_DIR = os.path.join(SPARKCHAIN_SDK_DIR, "libs")
ONLINE_TTS_CLI_PATH = os.path.join(SPARKCHAIN_SDK_DIR, "ai", "tts", "online_tts_cli")

# 发音人列表
OFFLINE_VOICES = {
    "xiaoyan": "讯飞小燕",
    "xiaofeng": "讯飞小峰",
}
ONLINE_VOICES = {
    "x4_yezi": "讯飞小露 (推荐)",
    "x4_xiaoyan": "讯飞小燕 (增强)",
    "xiaoyan": "讯飞小燕",
    "aisjiuxu": "讯飞许久",
    "aisxping": "讯飞小萍",
    "aisjinger": "讯飞小婧",
    "aisbabyxu": "讯飞许小宝",
}

DEFAULT_CONFIG = {
    "voice_name": "xiaoyan",
    "speed": 50,
    "volume": 50,
    "audio_dir": "",
    "last_texts": [],
    "engine": "offline",
    "sparkchain_appid": "",
    "sparkchain_api_key": "",
    "sparkchain_api_secret": "",
}


class SynthSignals(QObject):
    """合成线程信号"""
    finished = pyqtSignal(bool, str)   # 成功/失败, 消息
    status_update = pyqtSignal(str)     # 状态文本


class TTSConsole(QMainWindow):
    def __init__(self):
        super().__init__()
        self.config = self._load_config()
        self.audio_dir = self._resolve_audio_dir()
        self.synth_process = None
        self.synth_thread = None
        self.signals = SynthSignals()
        self.signals.finished.connect(self._on_synth_finished)
        self.signals.status_update.connect(self._on_status_update)

        self._init_ui()
        self._init_audio()
        self._refresh_audio_list()

    # ─── 配置管理 ──────────────────────────────────────
    def _load_config(self) -> dict:
        config = DEFAULT_CONFIG.copy()
        if os.path.exists(CONFIG_FILE):
            try:
                with open(CONFIG_FILE, 'r', encoding='utf-8') as f:
                    saved = json.load(f)
                config.update(saved)
            except (json.JSONDecodeError, IOError):
                pass
        return config

    def _save_config(self):
        self.config["voice_name"] = self.cb_voice.currentData() or self.cb_voice.currentText()
        self.config["speed"] = self.slider_speed.value()
        self.config["volume"] = self.slider_volume.value()
        self.config["engine"] = "online" if self.radio_online.isChecked() else "offline"
        try:
            with open(CONFIG_FILE, 'w', encoding='utf-8') as f:
                json.dump(self.config, f, ensure_ascii=False, indent=2)
        except IOError:
            pass

    def _resolve_audio_dir(self) -> str:
        """确定音频文件目录"""
        if self.config.get("audio_dir") and os.path.isdir(self.config["audio_dir"]):
            return self.config["audio_dir"]
        if os.path.isdir(DEFAULT_AUDIO_DIR):
            return os.path.abspath(DEFAULT_AUDIO_DIR)
        return os.path.expanduser("~/tts_audio")

    # ─── UI 初始化 ─────────────────────────────────────
    def _init_ui(self):
        self.setWindowTitle("TTS 导览语音控制台")
        self.setMinimumSize(900, 600)
        self.resize(1000, 650)

        central = QWidget()
        self.setCentralWidget(central)
        root = QVBoxLayout(central)
        root.setSpacing(8)

        # 上半部分: 左右分栏
        splitter = QSplitter(Qt.Horizontal)
        splitter.addWidget(self._create_preset_panel())
        splitter.addWidget(self._create_synth_panel())
        splitter.setSizes([350, 650])
        root.addWidget(splitter, stretch=1)

        # 下半部分: 参数设置
        root.addWidget(self._create_settings_panel())

        # 状态栏
        self.status_bar = QStatusBar()
        self.setStatusBar(self.status_bar)
        self.status_bar.showMessage("就绪 - 欢迎使用 TTS 导览语音控制台")

    def _create_preset_panel(self) -> QWidget:
        """预合成音频列表面板"""
        group = QGroupBox("预合成音频列表")
        layout = QVBoxLayout(group)

        self.list_audio = QListWidget()
        self.list_audio.setAlternatingRowColors(True)
        self.list_audio.itemDoubleClicked.connect(self._on_play_preset)
        self.list_audio.installEventFilter(self)
        layout.addWidget(self.list_audio)

        btn_row = QHBoxLayout()
        self.btn_play = QPushButton("播放选中")
        self.btn_play.clicked.connect(self._on_play_preset)
        self.btn_play.setMinimumHeight(36)

        self.btn_refresh = QPushButton("刷新列表")
        self.btn_refresh.clicked.connect(self._refresh_audio_list)
        self.btn_refresh.setMinimumHeight(36)

        btn_row.addWidget(self.btn_play)
        btn_row.addWidget(self.btn_refresh)
        layout.addLayout(btn_row)

        self.lbl_audio_count = QLabel("")
        layout.addWidget(self.lbl_audio_count)

        return group

    def _create_synth_panel(self) -> QWidget:
        """实时合成面板"""
        group = QGroupBox("实时文本合成")
        layout = QVBoxLayout(group)

        # 文本输入
        lbl_input = QLabel("请输入要合成的文本:")
        lbl_input.setFont(QFont("", 10, QFont.Bold))
        layout.addWidget(lbl_input)

        self.edit_text = QTextEdit()
        self.edit_text.setPlaceholderText("在此输入要合成语音的文字...")
        self.edit_text.setMaximumHeight(200)
        self.edit_text.setFont(QFont("", 11))
        layout.addWidget(self.edit_text)

        # 合成按钮
        btn_row = QHBoxLayout()
        self.btn_synth = QPushButton("合成并播放")
        self.btn_synth.setMinimumHeight(40)
        self.btn_synth.setFont(QFont("", 11, QFont.Bold))
        self.btn_synth.clicked.connect(self._on_synth_and_play)
        self.btn_synth.setStyleSheet("""
            QPushButton {
                background-color: #4CAF50;
                color: white;
                border: none;
                border-radius: 4px;
                padding: 8px 20px;
            }
            QPushButton:hover { background-color: #45a049; }
            QPushButton:disabled { background-color: #cccccc; }
        """)
        btn_row.addWidget(self.btn_synth)

        self.btn_clear = QPushButton("清空文本")
        self.btn_clear.clicked.connect(lambda: self.edit_text.clear())
        self.btn_clear.setMinimumHeight(40)
        btn_row.addWidget(self.btn_clear)
        layout.addLayout(btn_row)

        # 状态区域
        self.lbl_status = QLabel("状态: 就绪")
        self.lbl_status.setStyleSheet("color: #666; font-size: 10pt;")
        layout.addWidget(self.lbl_status)

        layout.addStretch()
        return group

    def _create_settings_panel(self) -> QWidget:
        """参数设置面板"""
        group = QGroupBox("合成参数设置")
        layout = QHBoxLayout(group)

        # 引擎选择
        engine_layout = QVBoxLayout()
        lbl = QLabel("合成引擎")
        lbl.setFont(QFont("", 9, QFont.Bold))
        engine_layout.addWidget(lbl)
        self.radio_offline = QRadioButton("离线合成")
        self.radio_online = QRadioButton("在线合成")
        self.radio_offline.setFont(QFont("", 9))
        self.radio_online.setFont(QFont("", 9))
        engine_layout.addWidget(self.radio_offline)
        engine_layout.addWidget(self.radio_online)

        if self.config.get("engine", "offline") == "online":
            self.radio_online.setChecked(True)
        else:
            self.radio_offline.setChecked(True)

        self.radio_offline.toggled.connect(self._on_engine_changed)
        self.radio_online.toggled.connect(self._on_engine_changed)

        self.btn_credential = QPushButton("凭证设置")
        self.btn_credential.setMinimumHeight(28)
        self.btn_credential.setFont(QFont("", 8))
        self.btn_credential.clicked.connect(self._show_credential_dialog)
        engine_layout.addWidget(self.btn_credential)
        layout.addLayout(engine_layout)

        # 发音人
        voice_layout = QVBoxLayout()
        lbl = QLabel("发音人")
        lbl.setFont(QFont("", 9, QFont.Bold))
        voice_layout.addWidget(lbl)
        self.cb_voice = QComboBox()
        self._populate_voice_list()
        voice_layout.addWidget(self.cb_voice)
        layout.addLayout(voice_layout)

        # 语速
        speed_layout = QVBoxLayout()
        self.lbl_speed = QLabel(f"语速: {self.config.get('speed', 50)}")
        self.lbl_speed.setFont(QFont("", 9, QFont.Bold))
        speed_layout.addWidget(self.lbl_speed)
        self.slider_speed = QSlider(Qt.Horizontal)
        self.slider_speed.setRange(0, 100)
        self.slider_speed.setValue(self.config.get("speed", 50))
        self.slider_speed.valueChanged.connect(
            lambda v: self.lbl_speed.setText(f"语速: {v}"))
        speed_layout.addWidget(self.slider_speed)
        layout.addLayout(speed_layout)

        # 音量
        vol_layout = QVBoxLayout()
        self.lbl_volume = QLabel(f"音量: {self.config.get('volume', 50)}")
        self.lbl_volume.setFont(QFont("", 9, QFont.Bold))
        vol_layout.addWidget(self.lbl_volume)
        self.slider_volume = QSlider(Qt.Horizontal)
        self.slider_volume.setRange(0, 100)
        self.slider_volume.setValue(self.config.get("volume", 50))
        self.slider_volume.valueChanged.connect(
            lambda v: self.lbl_volume.setText(f"音量: {v}"))
        vol_layout.addWidget(self.slider_volume)
        layout.addLayout(vol_layout)

        # 音频目录设置
        dir_layout = QVBoxLayout()
        lbl_dir = QLabel("音频目录")
        lbl_dir.setFont(QFont("", 9, QFont.Bold))
        dir_layout.addWidget(lbl_dir)
        self.lbl_audio_dir = QLabel(self.audio_dir)
        self.lbl_audio_dir.setStyleSheet("color: #999; font-size: 8pt;")
        self.lbl_audio_dir.setWordWrap(True)
        dir_layout.addWidget(self.lbl_audio_dir)
        layout.addLayout(dir_layout)

        return group

    # ─── 引擎切换 ──────────────────────────────────────
    def _populate_voice_list(self):
        """根据当前引擎填充发音人下拉框"""
        self.cb_voice.clear()
        if self.radio_online.isChecked():
            voices = ONLINE_VOICES
            default_voice = "x4_yezi"
        else:
            voices = OFFLINE_VOICES
            default_voice = "xiaoyan"
        for key, label in voices.items():
            self.cb_voice.addItem(label, key)
        # 恢复上次选择的发音人（如果存在于当前列表）
        saved = self.config.get("voice_name", "")
        idx = self.cb_voice.findData(saved)
        if idx >= 0:
            self.cb_voice.setCurrentIndex(idx)
        else:
            idx = self.cb_voice.findData(default_voice)
            if idx >= 0:
                self.cb_voice.setCurrentIndex(idx)

    def _on_engine_changed(self, checked: bool):
        """引擎切换时更新发音人列表和凭证检查"""
        if not checked:
            return
        self._populate_voice_list()
        if self.radio_online.isChecked():
            creds_ok = all([
                self.config.get("sparkchain_appid"),
                self.config.get("sparkchain_api_key"),
                self.config.get("sparkchain_api_secret"),
            ])
            if not creds_ok:
                self._show_credential_dialog()

    def _show_credential_dialog(self):
        """在线合成凭证设置对话框"""
        dlg = QDialog(self)
        dlg.setWindowTitle("在线合成凭证设置")
        dlg.setMinimumWidth(420)
        layout = QFormLayout(dlg)

        edit_appid = QLineEdit(self.config.get("sparkchain_appid", ""))
        edit_apikey = QLineEdit(self.config.get("sparkchain_api_key", ""))
        edit_secret = QLineEdit(self.config.get("sparkchain_api_secret", ""))
        edit_secret.setEchoMode(QLineEdit.Password)

        layout.addRow("APPID:", edit_appid)
        layout.addRow("APIKey:", edit_apikey)
        layout.addRow("APISecret:", edit_secret)

        hint = QLabel("请前往讯飞开放平台控制台获取语音合成服务的凭证")
        hint.setStyleSheet("color: #999; font-size: 9pt;")
        hint.setWordWrap(True)
        layout.addRow(hint)

        buttons = QDialogButtonBox(QDialogButtonBox.Ok | QDialogButtonBox.Cancel)
        buttons.accepted.connect(dlg.accept)
        buttons.rejected.connect(dlg.reject)
        layout.addRow(buttons)

        if dlg.exec_() == QDialog.Accepted:
            self.config["sparkchain_appid"] = edit_appid.text().strip()
            self.config["sparkchain_api_key"] = edit_apikey.text().strip()
            self.config["sparkchain_api_secret"] = edit_secret.text().strip()
            self._save_config()

    # ─── 音频播放 ──────────────────────────────────────
    def _init_audio(self):
        try:
            pygame.mixer.init()
        except pygame.error as e:
            QMessageBox.warning(self, "音频初始化失败",
                                f"无法初始化音频设备: {e}\n请检查声卡是否可用。")

    def _play_wav(self, wav_path: str):
        """播放指定的 WAV 文件"""
        if not os.path.exists(wav_path):
            self._set_status("错误: 音频文件不存在", error=True)
            return
        try:
            pygame.mixer.music.stop()
            pygame.mixer.music.load(wav_path)
            pygame.mixer.music.play()
            self._set_status(f"正在播放: {os.path.basename(wav_path)}")
        except pygame.error as e:
            self._set_status(f"播放失败: {e}", error=True)

    # ─── 预合成音频列表 ────────────────────────────────
    def _refresh_audio_list(self):
        self.list_audio.clear()
        if not os.path.isdir(self.audio_dir):
            self.lbl_audio_count.setText("音频目录不存在")
            return
        wav_files = sorted(
            glob.glob(os.path.join(self.audio_dir, "*.wav")),
            key=os.path.getmtime, reverse=True
        )
        for wf in wav_files:
            fname = os.path.basename(wf)
            mtime = datetime.fromtimestamp(os.path.getmtime(wf)).strftime("%Y-%m-%d %H:%M")
            item = QListWidgetItem(f"{fname}\n  {mtime}")
            item.setData(Qt.UserRole, wf)
            self.list_audio.addItem(item)
        self.lbl_audio_count.setText(f"共 {len(wav_files)} 个音频文件")

    def _on_play_preset(self):
        item = self.list_audio.currentItem()
        if item:
            wav_path = item.data(Qt.UserRole)
            self._play_wav(wav_path)

    def eventFilter(self, obj, event):
        """回车键播放选中音频"""
        from PyQt5.QtCore import QEvent
        if obj is self.list_audio and event.type() == QEvent.KeyPress:
            if event.key() == Qt.Key_Return or event.key() == Qt.Key_Enter:
                self._on_play_preset()
                return True
        return super().eventFilter(obj, event)

    # ─── 实时合成 ──────────────────────────────────────
    def _on_synth_and_play(self):
        text = self.edit_text.toPlainText().strip()
        if not text:
            QMessageBox.information(self, "提示", "请先输入要合成的文字。")
            return

        # 在线模式下检查凭证
        if self.radio_online.isChecked():
            if not all([
                self.config.get("sparkchain_appid"),
                self.config.get("sparkchain_api_key"),
                self.config.get("sparkchain_api_secret"),
            ]):
                QMessageBox.warning(self, "缺少凭证",
                                    "请先设置在线合成凭证再合成。")
                self._show_credential_dialog()
                return

        self._set_ui_enabled(False)
        self.btn_synth.setText("合成中...")

        if self.radio_online.isChecked():
            self._set_status("正在连接云端语音服务，请稍候...")
        else:
            self._set_status("正在本地合成语音，请稍候...")

        # 保存最近使用的文本
        if text not in self.config.get("last_texts", []):
            self.config.setdefault("last_texts", []).insert(0, text)
            self.config["last_texts"] = self.config["last_texts"][:10]

        # 在新线程中执行合成
        self.synth_thread = threading.Thread(
            target=self._run_synthesis, args=(text,), daemon=True)
        self.synth_thread.start()

    def _run_synthesis(self, text: str):
        """在子线程中运行语音合成"""
        voice = self.cb_voice.currentData() or self.cb_voice.currentText()
        speed = self.slider_speed.value()
        volume = self.slider_volume.value()
        use_online = self.radio_online.isChecked()

        if use_online:
            self._run_online_synthesis(text, voice, speed, volume)
        else:
            self._run_offline_synthesis(text, voice, speed, volume)

    def _run_online_synthesis(self, text: str, voice: str, speed: int, volume: int):
        """在线合成：调用 SparkChain CLI 工具"""
        prefix = "online"
        timestamp = datetime.now().strftime("%Y-%m-%d_%H:%M:%S")
        output_path = os.path.join(
            os.path.abspath(self.audio_dir), f"{prefix}_{timestamp}.wav")

        cmd = [
            ONLINE_TTS_CLI_PATH,
            "--text", text,
            "--voice", voice,
            "--speed", str(speed),
            "--volume", str(volume),
            "--output", output_path,
            "--appid", self.config.get("sparkchain_appid", ""),
            "--apikey", self.config.get("sparkchain_api_key", ""),
            "--apisecret", self.config.get("sparkchain_api_secret", ""),
        ]

        self.signals.status_update.emit(f"在线合成: voice={voice} speed={speed} volume={volume}")

        env = os.environ.copy()
        env["LD_LIBRARY_PATH"] = SPARKCHAIN_LIBS_DIR + ":" + env.get("LD_LIBRARY_PATH", "")

        try:
            result = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                timeout=60,
                env=env,
                cwd=os.path.dirname(ONLINE_TTS_CLI_PATH),
            )
            if result.returncode == 0:
                self.signals.finished.emit(True, "在线合成完成")
            else:
                err_msg = result.stderr.strip() or result.stdout.strip() or "未知错误"
                self.signals.finished.emit(False, f"在线合成失败: {err_msg}")
        except subprocess.TimeoutExpired:
            self.signals.finished.emit(False, "在线合成超时 (60s)")
        except FileNotFoundError:
            self.signals.finished.emit(
                False,
                f"未找到在线合成工具。请确认已编译:\n{ONLINE_TTS_CLI_PATH}"
            )
        except Exception as e:
            self.signals.finished.emit(False, f"在线合成异常: {str(e)}")

    def _run_offline_synthesis(self, text: str, voice: str, speed: int, volume: int):
        """离线合成：调用 ros2 run tts_node"""
        audio_dir_arg = os.path.abspath(self.audio_dir)
        cmd = [
            "ros2", "run", "tts", "tts_node",
            "--ros-args",
            "--params-file", TTS_PARAMS_FILE,
            "-p", f"tts_text:={text}",
            "-p", f"voice_name:={voice}",
            "-p", f"speed:={speed}",
            "-p", f"volume:={volume}",
            "-p", f"save_dir:={audio_dir_arg}",
            "-p", f"source_path:={PROJECT_ROOT}",
        ]

        self.signals.status_update.emit(f"离线合成: voice={voice} speed={speed} volume={volume}")

        try:
            result = subprocess.run(
                cmd,
                capture_output=True,
                text=True,
                timeout=60,
                env=os.environ.copy()
            )
            if result.returncode == 0:
                # 重命名输出文件，添加 offline_ 前缀
                wav_files = sorted(
                    glob.glob(os.path.join(audio_dir_arg, "*.wav")),
                    key=os.path.getmtime, reverse=True
                )
                if wav_files:
                    newest = wav_files[0]
                    fname = os.path.basename(newest)
                    if not fname.startswith("offline_"):
                        new_name = os.path.join(audio_dir_arg, "offline_" + fname)
                        os.rename(newest, new_name)
                self.signals.finished.emit(True, "离线合成完成")
            else:
                err_msg = result.stderr.strip() or result.stdout.strip() or "未知错误"
                self.signals.finished.emit(False, f"离线合成失败 (code={result.returncode}): {err_msg}")
        except subprocess.TimeoutExpired:
            self.signals.finished.emit(False, "离线合成超时 (60s)")
        except FileNotFoundError:
            self.signals.finished.emit(
                False,
                "未找到 ros2 命令。请先 source ROS2 环境:\n"
                "source /opt/ros/humble/setup.bash\n"
                "source install/setup.bash"
            )
        except Exception as e:
            self.signals.finished.emit(False, f"离线合成异常: {str(e)}")

    def _on_synth_finished(self, success: bool, message: str):
        self._set_ui_enabled(True)
        self.btn_synth.setText("合成并播放")
        if success:
            self._set_status("合成完毕，正在播放...")
            wav_files = sorted(
                glob.glob(os.path.join(self.audio_dir, "*.wav")),
                key=os.path.getmtime, reverse=True
            )
            if wav_files:
                self._play_wav(wav_files[0])
                self._refresh_audio_list()
            else:
                self._set_status("错误: 未找到生成的音频文件", error=True)
        else:
            self._set_status(message, error=True)
            QMessageBox.critical(self, "合成失败", message)

    def _on_status_update(self, text: str):
        self._set_status(text)

    # ─── UI 辅助方法 ───────────────────────────────────
    def _set_ui_enabled(self, enabled: bool):
        self.btn_synth.setEnabled(enabled)
        self.edit_text.setEnabled(enabled)
        self.btn_play.setEnabled(enabled)
        self.list_audio.setEnabled(enabled)
        self.cb_voice.setEnabled(enabled)
        self.slider_speed.setEnabled(enabled)
        self.slider_volume.setEnabled(enabled)
        self.radio_offline.setEnabled(enabled)
        self.radio_online.setEnabled(enabled)
        self.btn_credential.setEnabled(enabled)

    def _set_status(self, text: str, error: bool = False):
        self.lbl_status.setText(f"状态: {text}")
        color = "#c0392b" if error else "#666"
        self.lbl_status.setStyleSheet(f"color: {color}; font-size: 10pt;")
        if error:
            self.status_bar.showMessage(text)

    # ─── 窗口关闭 ──────────────────────────────────────
    def closeEvent(self, event):
        self._save_config()
        pygame.mixer.quit()
        event.accept()


def main():
    app = QApplication(sys.argv)
    app.setStyle("Fusion")

    # 支持命令行指定音频目录
    if len(sys.argv) > 1:
        window = TTSConsole()
        window.audio_dir = os.path.abspath(sys.argv[1])
        window.config["audio_dir"] = window.audio_dir
        window.lbl_audio_dir.setText(window.audio_dir)
        window._refresh_audio_list()
    else:
        window = TTSConsole()

    window.show()
    sys.exit(app.exec_())


if __name__ == "__main__":
    main()
