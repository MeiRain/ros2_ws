from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument(
            "address", default_value="0.0.0.0",
            description="Foxglove Bridge listen address.",
        ),
        DeclareLaunchArgument(
            "port", default_value="8765",
            description="Foxglove Bridge WebSocket port.",
        ),
        Node(
            package="foxglove_bridge",
            executable="foxglove_bridge",
            parameters=[{
                "address": ParameterValue(LaunchConfiguration("address"), value_type=str),
                "port": ParameterValue(LaunchConfiguration("port"), value_type=int),
                "topic_whitelist": [
                    r"^/(odometry|path|tf|tf_static)$",
                    r"^/d435i/infra1/image_rect_raw/compressed$",
                    r"^/d435i/depth/cloud$",
                    r"^/fmu/out/battery_status(_v[0-9]+)?$",
                ],
                "capabilities": ["connectionGraph"],
                "sysinfo": False,
            }],
            output="screen",
        ),
    ])
