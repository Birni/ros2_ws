from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package='my_first_pkg',
            executable='talker',
            name='my_talker',
            output='screen',
        ),
        Node(
            package='my_first_pkg',
            executable='listener',
            name='my_listener',
            output='screen',
        ),
        Node(
            package='my_first_pkg',
            executable='param_demo',
            name='param_demo',
            output='screen',
            parameters=[{
                'greeting': 'Started via launch file',
                'period_ms': 500,
            }],
        ),
    ])
