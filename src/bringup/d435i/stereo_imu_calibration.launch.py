from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        Node(
            package="realsense2_camera",
            executable="realsense2_camera_node",
            name="d435i",
            namespace="/",
            output="screen",
            parameters=[{
                "enable_color": False,
                "enable_depth": False,
                "enable_infra": False,
                "enable_infra1": True,
                "enable_infra2": True,
                "depth_module.infra_profile": "640,480,30",
                "depth_module.infra1_format": "Y8",
                "depth_module.infra2_format": "Y8",
                "depth_module.emitter_enabled": 0,
                "enable_sync": True,
                "enable_gyro": True,
                "enable_accel": True,
                "gyro_fps": 200,
                "accel_fps": 100,
                "unite_imu_method": 2,
                "enable_rgbd": False,
                "pointcloud.enable": False,
                "align_depth.enable": False,
                "publish_tf": False,
            }],
        ),
    ])
