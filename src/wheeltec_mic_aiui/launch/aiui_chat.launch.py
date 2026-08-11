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
