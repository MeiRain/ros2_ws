from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, ExecuteProcess, IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PathJoinSubstitution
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
        IncludeLaunchDescription(PythonLaunchDescriptionSource(camera_launch)),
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
