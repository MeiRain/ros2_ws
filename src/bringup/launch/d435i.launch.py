from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import PathJoinSubstitution
from launch_ros.substitutions import FindPackageShare


def generate_launch_description():
    driver_share = FindPackageShare("realsense2_camera")
    driver_launch = PathJoinSubstitution([
        driver_share, "launch", "rs_launch.py",
    ])
    camera_config = PathJoinSubstitution([
        driver_share, "config", "d435i.yaml",
    ])

    return LaunchDescription([
        IncludeLaunchDescription(
            PythonLaunchDescriptionSource(driver_launch),
            launch_arguments={
                "camera_namespace": "/",
                "camera_name": "d435i",
                "config_file": camera_config,
            }.items(),
        ),
    ])
