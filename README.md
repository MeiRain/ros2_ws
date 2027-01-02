# ros2_ws

以下命令以 Ubuntu 24.04 为例。拉取源码和编译第三方 SDK 可以在未安装 ROS 的机器上执行。

## 拉取源码

```bash
sudo apt update
sudo apt install -y git

git clone --branch jazzy --recurse-submodules https://github.com/MeiRain/ros2_ws.git ~/ros2_ws
cd ~/ros2_ws
```

`--recurse-submodules` 会把所有子模块检出到工作区记录的版本。已有工作区时用下面的命令更新。

```bash
cd ~/ros2_ws
git pull --ff-only
git submodule sync --recursive
git submodule update --init --recursive
```

## 编译第三方 SDK

- `3rdparty/librealsense`。[librealsense 官方 Linux 编译教程](https://github.com/realsenseai/librealsense/blob/master/doc/installation.md)
- `3rdparty/Livox-SDK2`。[Livox-SDK2 官方 Ubuntu 编译教程](https://github.com/Livox-SDK/Livox-SDK2#22-instruction-for-ubuntu-2004)

## 编译工作区

### 准备

在装好 ROS 2 Jazzy 和所需 SDK 后执行。首次使用 rosdep 时先运行 `sudo rosdep init`。

```bash
cd ~/ros2_ws
sudo apt install -y build-essential cmake pkg-config python3-colcon-common-extensions python3-rosdep python3-dev
source /opt/ros/jazzy/setup.bash

cp src/drivers/livox-ros/package_ROS2.xml src/drivers/livox-ros/package.xml
rosdep update
rosdep install --from-paths src --ignore-src --rosdistro jazzy --skip-keys librealsense2 -y

build_pkg() {
  colcon build --base-paths src --symlink-install --packages-select "$@" &&
    source install/local_setup.bash
}
```

在同一个终端按依赖顺序逐条执行。每次 `build_pkg` 只编译指定的包。

### 驱动

#### RealSense

```bash
build_pkg realsense2_camera_msgs
build_pkg realsense2_camera
build_pkg realsense2_description
build_pkg realsense2_rviz_plugin
```

#### Livox

```bash
build_pkg livox_ros_driver2 --cmake-args -DROS_EDITION=ROS2 -DDISTRO_ROS=jazzy
```

#### Oradar

```bash
build_pkg oradar_lidar
```

### 定位算法

#### VINS-Fusion

```bash
build_pkg camera_models
build_pkg vins
build_pkg loop_fusion
build_pkg global_fusion
```

#### FAST-LIO2

先编译 `livox_ros_driver2`。

```bash
build_pkg fast_lio
```

#### OpenVINS

```bash
build_pkg ov_core
build_pkg ov_init
build_pkg ov_msckf
build_pkg ov_eval
build_pkg ov_data
```

### Bringup

先编译 `realsense2_camera` 和 `vins`。

```bash
build_pkg bringup
```

新终端加载编译结果。

```bash
source ~/ros2_ws/install/setup.bash
```

## 树莓派 5 上运行 D435i + VINS，在 Mac 上显示

树莓派使用 Ubuntu 24.04 ARM64 和 ROS 2 Jazzy。编译好 `realsense2_camera`、`camera_models`、`vins` 和 `bringup` 后，在树莓派上安装 Bridge 和图像压缩插件。

```bash
sudo apt install ros-jazzy-foxglove-bridge ros-jazzy-compressed-image-transport
source ~/ros2_ws/install/setup.bash
ros2 launch bringup vio_d435i.launch.py
```

在另一个终端启动 Foxglove Bridge。

```bash
source ~/ros2_ws/install/setup.bash
ros2 launch bringup foxglove.launch.py
```

在同一局域网的 Mac 上打开 Foxglove Desktop，选择 **Open connection → Foxglove WebSocket**，填入 `ws://<树莓派 IP>:8765`。在 3D 面板将固定参考系和显示参考系都设为 `world`，开启 `/path`。可在同一面板开启 `/d435i/depth/cloud` 查看深度点云，也可在 Image 面板选择 `/d435i/infra1/image_rect_raw/compressed` 查看左目。 [Foxglove ROS 2 连接说明](https://docs.foxglove.dev/docs/getting-started/frameworks/ros2)

Bridge 默认监听 TCP `8765`，可用 `port` 和 `address` 指定端口与监听地址。最新的 D435i 内参、外参和 IMU 参数见 VINS-Fusion 子模块的标定记录。 [D435i 标定记录](src/localization/vins-fusion/config/realsense_d435i/README.md)
