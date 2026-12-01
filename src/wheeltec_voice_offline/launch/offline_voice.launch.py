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
    share_dir = get_package_share_directory('wheeltec_voice_offline')
    default_config = os.path.join(share_dir, 'config', 'offline_voice.yaml')
    default_reference = os.path.join(share_dir, 'assets', 'tts_reference.wav')

    return LaunchDescription([
        DeclareLaunchArgument('models_dir', default_value=default_models),
        DeclareLaunchArgument('mic_device', default_value='hw:CARD=XFMDPV0018,DEV=0'),
        DeclareLaunchArgument('speaker_device', default_value='plughw:CARD=Device,DEV=0'),
        DeclareLaunchArgument('config_file', default_value=default_config),
        DeclareLaunchArgument('tts_model_name',
                              default_value='sherpa-onnx-zipvoice-distill-int8-zh-en-emilia'),
        DeclareLaunchArgument('tts_model_type', default_value='auto'),
        DeclareLaunchArgument('tts_vocoder',
                              default_value=[LaunchConfiguration('models_dir'),
                                             '/vocos_24khz.onnx']),
        DeclareLaunchArgument('tts_reference_wav', default_value=default_reference),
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
                                      '/sherpa-onnx-streaming-zipformer-zh-14M-2023-02-23'],
                    'tts_model_dir': [LaunchConfiguration('models_dir'), '/',
                                      LaunchConfiguration('tts_model_name')],
                    'tts_model_type': LaunchConfiguration('tts_model_type'),
                    'tts_vocoder': LaunchConfiguration('tts_vocoder'),
                    'tts_reference_wav': LaunchConfiguration('tts_reference_wav'),
                },
            ],
        ),
    ])
