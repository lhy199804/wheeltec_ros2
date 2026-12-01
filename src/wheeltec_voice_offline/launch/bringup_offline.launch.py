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
        DeclareLaunchArgument('tts_model_name',
                              default_value='sherpa-onnx-zipvoice-distill-int8-zh-en-emilia'),
        DeclareLaunchArgument('tts_model_type', default_value='auto'),
        mic_driver,
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(
                os.path.join(get_package_share_directory('wheeltec_voice_offline'),
                             'launch', 'offline_voice.launch.py')),
            launch_arguments={
                'models_dir': LaunchConfiguration('models_dir'),
                'mic_device': LaunchConfiguration('mic_device'),
                'speaker_device': LaunchConfiguration('speaker_device'),
                'tts_model_name': LaunchConfiguration('tts_model_name'),
                'tts_model_type': LaunchConfiguration('tts_model_type'),
            }.items(),
        ),
        _include('ollama_ros_chat', 'ollama_ros_chat.launch.py'),
        chat_node,
        command_node,
    ])
