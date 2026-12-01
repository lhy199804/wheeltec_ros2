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
                    'tts_model_dir': [LaunchConfiguration('models_dir'), '/sherpa-onnx-vits-zh-ll'],
                },
            ],
        ),
    ])
