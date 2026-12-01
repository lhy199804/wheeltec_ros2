import os
from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch_ros.actions import Node
from ament_index_python.packages import get_package_share_directory

def generate_launch_description():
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
        parameters=[{
            "audio_preprocessor.enable": True,
            "audio_preprocessor.target_rms": 0.1,
            "audio_preprocessor.max_gain": 20.0,
            "audio_preprocessor.noise_gate_rms": 0.005,
            "audio_preprocessor.attack": 0.3,
            "audio_preprocessor.release": 0.1,
        }]
    )

    chat_service = Node(
        package="wheeltec_mic_aiui",
        executable="chat_service",
        output='screen',
    )

    latency_viewer = Node(
        package="wheeltec_mic_aiui",
        executable="latency_viewer.py",
        output='screen',
    )

    ollama_chat_launch = IncludeLaunchDescription(
        PythonLaunchDescriptionSource([
            os.path.join(
                get_package_share_directory('ollama_ros_chat'),
                'launch',
                'ollama_ros_chat.launch.py'
            )
        ])
    )

    ld = LaunchDescription()

    ld.add_action(ollama_chat_launch)
    ld.add_action(wheeltec_mic)
    ld.add_action(wheeltec_mic_aiui)
    ld.add_action(chat_service)
    ld.add_action(latency_viewer)

    return ld