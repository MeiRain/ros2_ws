# D435i 标定命令

## 一键录制并转换为 ROS 1 `.bag`

首次使用时安装转换工具并编译 `bringup`。已有 `d435i-rosbags` 环境可跳过前三条命令。

```bash
sudo apt install python3.12-venv
python3 -m venv ~/.venvs/d435i-rosbags
~/.venvs/d435i-rosbags/bin/python -m pip install rosbags

cd ~/ros2_ws
source /opt/ros/jazzy/setup.bash
colcon build --packages-select bringup --symlink-install
```

接好相机，关闭占用相机的程序。在新终端执行 `source ~/ros2_ws/install/setup.bash`，按需选择一条命令。

```bash
# 纯双目，左右红外 6 Hz
python3 ~/ros2_ws/src/bringup/scripts/record_calibration.py stereo

# 双目 + IMU，左右红外 30 Hz、合成 IMU 约 200 Hz
python3 ~/ros2_ws/src/bringup/scripts/record_calibration.py stereo_imu

# 静置 IMU 噪声测量，约 200 Hz
python3 ~/ros2_ws/src/bringup/scripts/record_calibration.py imu_noise
```

也可用 `ros2 run bringup record_calibration stereo` 等命令启动安装后的脚本。修改脚本后，重新编译 `bringup` 才能更新这个入口。

命令会启动相机，收到所有话题后提示「开始录制」，随后显示动作建议、录制时长和各路平均频率。按一次 **Ctrl+C** 停止并自动转换，等终端显示「转换完成」。

标定资料按用途存放在 `~/ros2_ws/others/d435i/` 下。

| 目录 | 用途 |
| --- | --- |
| `imu_bias_calib/` | IMU 六面零偏校准脚本、原始数据和校准结果 |
| `imu_noise_calib/` | IMU 静置噪声测量 |
| `stereo_calib/` | 纯双目标定 |
| `stereo_imu_calib/` | 双目与 IMU 联合标定 |

一键录制会在对应目录下创建 `年月日_时分秒/` 子目录。转换后核对各话题和消息数，校验通过后自动删除本次 ROS 2 原始包，只保留 `.bag`。转换或校验失败时保留原始包，并打印重试命令。

传到 Mac 时，用终端打印的 `.bag` 路径替换下文 `scp` 的源路径。下文的手动启动、录包和转换步骤可跳过。

## 纯双目标定

**1. 启动和看图**。使用 `640×480 @ 6 Hz`，直接录同期输出的左右红外图像。

```bash
# 终端 1，启动相机
source ~/ros2_ws/install/setup.bash
ros2 launch bringup stereo_calibration.launch.py
```

```bash
# 终端 2 和 3，查看 infra1 和 infra2 的 image_rect_raw，确认两路都能看清标签
source ~/ros2_ws/install/setup.bash
ros2 run rqt_image_view rqt_image_view
```

**2. 录包**。固定屏幕上的 AprilGrid，手持相机缓慢移动。前后取近、中、远，左右和上下覆盖四边、四角，再补几个斜视角度。换姿态后停一下，保证左右目都能看到清晰的共同标签。

```bash
# 终端 4，默认录成 MCAP，录完按 Ctrl+C
mkdir -p ~/ros2_ws/others/d435i/stereo_calib
cd ~/ros2_ws/others/d435i/stereo_calib
source ~/ros2_ws/install/setup.bash
ros2 bag record -o d435i_stereo_calibration --topics \
  /d435i/infra1/image_rect_raw /d435i/infra2/image_rect_raw
```

**3. 转换**

首次使用时，先按文首命令安装 Rosbags。

```bash
~/.venvs/d435i-rosbags/bin/rosbags-convert \
  --src d435i_stereo_calibration --dst d435i_stereo_calibration.bag
```

**4. 打开并验证 Docker GUI**

```bash
# Mac终端（开机只需执行一次）
/opt/X11/bin/xauth -i nlist :0 |
  sed 's/^..../ffff/' |
  docker exec -i kalibr xauth -f /tmp/kalibr.Xauthority nmerge -
```

```bash
# 容器终端验证
source /catkin_ws/devel/setup.bash
python3 -c 'import tkinter as tk; w=tk.Tk(); w.destroy(); print("X11 OK")'
```

**5. 转移文件**

```bash
# Mac终端
scp meirain@Ubuntu-24-04.local:~/ros2_ws/others/d435i/stereo_calib/d435i_stereo_calibration.bag \
  /Users/meirain/Documents/Docker/kalibr_data/
```

**6. 跑 Kalibr**

把 `d435i_stereo_calibration.bag` 和 `aprilgrid.yaml` 放在容器的 `/data` 目录。

```bash
# 容器终端
cd /data
rosrun kalibr kalibr_calibrate_cameras \
  --bag d435i_stereo_calibration.bag \
  --target aprilgrid.yaml \
  --models pinhole-radtan pinhole-radtan \
  --topics /d435i/infra1/image_rect_raw /d435i/infra2/image_rect_raw
```

## IMU 六面零偏校准

接入 D435i，退出占用相机的节点或 Viewer。

```bash
# 首次安装依赖
~/.venvs/d435i-rosbags/bin/python -m pip install pyrealsense2==2.59.2.11152

# 运行校准
cd ~/ros2_ws/others/d435i/imu_bias_calib
~/.venvs/d435i-rosbags/bin/python rs-imu-calibration.py
```

依次按照安装螺孔朝下、左、上、右，这四次镜头都朝外，然后是镜头朝下、朝上顺序校准。结果会保存到当前目录，同名文件会被覆盖。最后选 `Y` 写入相机，选 `N` 只保留本地结果。

## IMU 噪声测量

### 静置录包（ROS 2）

把 D435i 放在稳固、少振动的台面上，全程保持静止。加速度计为 `100 Hz`，陀螺仪为 `200 Hz`，只录约 `200 Hz` 的合成 IMU 话题 `/d435i/imu`。先短录检查时间戳间隔接近 `5 ms`、无回跳或明显断档，再静置录至少 3 小时。

```bash
# 终端 1，启动 IMU
source ~/ros2_ws/install/setup.bash
ros2 launch bringup imu_noise.launch.py
```

```bash
# 正式录包，录完按 Ctrl+C
mkdir -p ~/ros2_ws/others/d435i/imu_noise_calib
cd ~/ros2_ws/others/d435i/imu_noise_calib
ros2 bag record -o d435i_imu_noise --topics /d435i/imu
ros2 bag info d435i_imu_noise
```

```bash
# 转换成 ROS 1 bag
~/.venvs/d435i-rosbags/bin/rosbags-convert \
  --src d435i_imu_noise --dst d435i_imu_noise.bag
```

在 Mac 终端把转好的包传到容器挂载为 `/data` 的目录。

```bash
scp meirain@Ubuntu-24-04.local:~/ros2_ws/others/d435i/imu_noise_calib/d435i_imu_noise.bag \
  ~/Documents/Docker/kalibr_data/
```

### 生成 imu.yaml（ROS 1）

在已安装 `allan_variance_ros` 的 ROS 1 环境或容器里运行，从能访问 `d435i_imu_noise.bag` 的目录开始。

```bash
# 终端 1 运行 `roscore`。
source /catkin_ws/devel/setup.bash
roscore
```

```bash
# 终端 2 配置分析话题、频率和时长（秒）
(
set -e
source /catkin_ws/devel/setup.bash
out=/data/d435i_imu_allan
mkdir "$out"
printf '%s\n' 'imu_topic: /d435i/imu' 'imu_rate: 200' 'measure_rate: 200' 'sequence_time: 10800' > "$out/config.yaml"
rosrun allan_variance_ros cookbag.py --input /data/d435i_imu_noise.bag --output "$out/imu_cooked.bag"
rosrun allan_variance_ros allan_variance "$out" "$out/config.yaml"
cd "$out"
MPLBACKEND=Agg rosrun allan_variance_ros analysis.py --data allan_variance.csv --config config.yaml --output imu.yaml
cat imu.yaml
)
```

## 双目 + IMU 联合标定

**1. 启动相机。** 左右红外 `640×480 @ 30 Hz`，加速度计 `100 Hz`，陀螺仪 `200 Hz`，合成 `/d435i/imu` 约 `200 Hz`。

```bash
source ~/ros2_ws/install/setup.bash
ros2 launch bringup stereo_imu_calibration.launch.py
```

**2. 录包并转换。** 固定 AprilGrid，手持相机平滑移动约 30–60 秒。做左右转、俯仰、侧转，配合前后、左右、上下平移，让两个镜头都看清图案。

```bash
# Ubuntu 另开终端，录完按 Ctrl+C
source ~/ros2_ws/install/setup.bash
mkdir -p ~/ros2_ws/others/d435i/stereo_imu_calib
cd ~/ros2_ws/others/d435i/stereo_imu_calib
ros2 bag record -o d435i_stereo_imu_calibration --topics \
  /d435i/infra1/image_rect_raw /d435i/infra2/image_rect_raw /d435i/imu

# 确认三个话题都有数据，再转成 ROS 1 bag
ros2 bag info d435i_stereo_imu_calibration
~/.venvs/d435i-rosbags/bin/rosbags-convert \
  --src d435i_stereo_imu_calibration --dst d435i_stereo_imu_calibration.bag
```

**3. 传到 Mac，运行 Kalibr。** 准备纯双目标定得到的 `camchain-d435i_stereo_calibration.yaml`、`aprilgrid.yaml` 和 `d435i_imu_allan/imu.yaml`。噪声配置应来自同一台相机、同一组 IMU 采样率和插值设置，话题为 `/d435i/imu`。

```bash
# Mac 终端
scp meirain@Ubuntu-24-04.local:~/ros2_ws/others/d435i/stereo_imu_calib/d435i_stereo_imu_calibration.bag \
  ~/Documents/Docker/kalibr_data/
```

```bash
# Kalibr 容器终端
source /catkin_ws/devel/setup.bash
cd /data
rosrun kalibr kalibr_calibrate_imu_camera \
  --bag d435i_stereo_imu_calibration.bag \
  --cam camchain-d435i_stereo_calibration.yaml \
  --imu d435i_imu_allan/imu.yaml \
  --target aprilgrid.yaml
```

保留生成的 `camchain-imucam-*.yaml`，检查报告里的 IMU 时间间隔和相机–IMU 时间偏移。 [Kalibr 相机–IMU 标定](https://github.com/ethz-asl/kalibr/wiki/camera-imu-calibration)
