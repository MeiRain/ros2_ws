from launch import LaunchDescription
from launch.actions import (
    DeclareLaunchArgument,
    ExecuteProcess,
    GroupAction,
    IncludeLaunchDescription,
    UnsetLaunchConfiguration,
)
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import ExecutableInPackage, FindPackageShare


def generate_launch_description():
    bringup_share = FindPackageShare("bringup")
    camera_launch = PathJoinSubstitution([
        bringup_share, "launch", "d435i.launch.py",
    ])
    default_vins_config = PathJoinSubstitution([
        FindPackageShare("vins"), "config", "realsense_d435i",
        "realsense_stereo_imu_config.yaml",
    ])

    return LaunchDescription([
        DeclareLaunchArgument(
            "vins_config",
            default_value=default_vins_config,
            description="Path to the calibrated D435i stereo-IMU configuration.",
        ),
        GroupAction([
            # The RealSense launcher checks the arguments visible in its scope.
            UnsetLaunchConfiguration("vins_config"),
            IncludeLaunchDescription(PythonLaunchDescriptionSource(camera_launch)),
        ]),
        Node(
            package="bringup",
            executable="d435i_depth_tf",
            parameters=[{"vins_config": ParameterValue(LaunchConfiguration("vins_config"), value_type=str)}],
            output="screen",
        ),
        Node(
            package="bringup",
            executable="d435i_depth_cloud",
            output="screen",
        ),
        ExecuteProcess(
            # vins_node expects the configuration path as its sole argument.
            cmd=[
                ExecutableInPackage(package="vins", executable="vins_node"),
                LaunchConfiguration("vins_config"),
            ],
            name="vins_node",
            output="screen",
        ),
    ])
