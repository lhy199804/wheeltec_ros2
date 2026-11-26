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
