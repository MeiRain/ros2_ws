#!/usr/bin/env python3

import argparse
from datetime import datetime
from functools import partial
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
from threading import Event
import time

import rclpy
from rclpy.qos import qos_profile_sensor_data
from rclpy.signals import SignalHandlerOptions
import rosbag2_py
from sensor_msgs.msg import Image, Imu


STEREO = {
    "左目": ("/d435i/infra1/image_rect_raw", Image),
    "右目": ("/d435i/infra2/image_rect_raw", Image),
}
IMU = {"IMU": ("/d435i/imu", Imu)}
MODES = {
    "stereo": (
        "stereo_calibration", STEREO,
        "双目 6 Hz。缓慢移动相机，覆盖四角、四边和不同距离，换姿态后稍停。",
    ),
    "stereo_imu": (
        "stereo_imu_calibration", STEREO | IMU,
        "双目 30 Hz + IMU 200 Hz。平滑地绕三轴转动并平移，保持标定板清晰可见，建议 30–60 秒。",
    ),
    "imu_noise": (
        "imu_noise", IMU,
        "IMU 200 Hz。保持相机静止，避免振动，正式测量建议至少 3 小时。",
    ),
}
CONVERTER = Path.home() / ".venvs/d435i-rosbags/bin/rosbags-convert"
OUTPUT_DIR = Path.home() / "ros2_ws/others/d435i"


def stop_camera(camera):
    if camera.poll() is None:
        camera.send_signal(signal.SIGINT)
        try:
            camera.wait(timeout=12)
        except subprocess.TimeoutExpired:
            os.killpg(camera.pid, signal.SIGTERM)
            camera.wait(timeout=5)


def record(node, mode, stopped):
    launch_name, streams, instructions = MODES[mode]
    counts = dict.fromkeys(streams, 0)
    last_seen = {}
    writer = None

    def receive(label, data):
        # A blocking spin_once can wake on the first frame after Ctrl+C.
        if stopped.is_set():
            return
        last_seen[label] = time.monotonic()
        if writer is not None:
            topic, _ = streams[label]
            writer.write(topic, data, node.get_clock().now().nanoseconds)
            counts[label] += 1

    for label, (topic, message_type) in streams.items():
        node.create_subscription(
            message_type, topic, partial(receive, label), qos_profile_sensor_data, raw=True
        )

    print(f"正在启动 D435i，等待{'、'.join(streams)} 数据……", flush=True)
    camera = subprocess.Popen(
        ["ros2", "launch", "bringup", launch_name + ".launch.py"],
        start_new_session=True,
    )
    try:
        deadline = time.monotonic() + 30
        while not stopped.is_set() and len(last_seen) < len(streams):
            rclpy.spin_once(node, timeout_sec=0.2)
            if camera.poll() is not None or time.monotonic() >= deadline:
                missing = [topic for key, (topic, _) in streams.items() if key not in last_seen]
                raise RuntimeError(f"启动失败，未收到 {', '.join(missing)}，请检查相机连接和占用情况。")
        if stopped.is_set():
            print("已取消录制。")
            return None

        session = OUTPUT_DIR / f"{mode}_calib" / datetime.now().strftime("%Y%m%d_%H%M%S")
        session.mkdir(parents=True)
        source = session / f"d435i_{launch_name}"
        print(f"本次录制目录  {session}", flush=True)
        writer = rosbag2_py.SequentialWriter()
        writer.open(
            rosbag2_py.StorageOptions(uri=str(source), storage_id="mcap"),
            rosbag2_py.ConverterOptions("cdr", "cdr"),
        )
        for index, (topic, message_type) in enumerate(streams.values()):
            writer.create_topic(rosbag2_py.TopicMetadata(
                id=index, name=topic, type=f"sensor_msgs/msg/{message_type.__name__}",
                serialization_format="cdr",
            ))

        print(f"开始录制。{instructions}\n按一次 Ctrl+C 停止并自动转换。", flush=True)
        start = time.monotonic()
        interval = 30 if mode == "imu_noise" else 5
        next_report = start + interval
        while not stopped.is_set():
            rclpy.spin_once(node, timeout_sec=0.2)
            now = time.monotonic()
            if now >= next_report:
                elapsed = now - start
                rates = "  ".join(f"{key} {n / elapsed:.1f} Hz" for key, n in counts.items())
                print(f"[{time.strftime('%H:%M:%S', time.gmtime(elapsed))}] 平均频率  {rates}", flush=True)
                next_report = now + interval
            missing = [key for key, stamp in last_seen.items() if now - stamp > 5]
            if missing or camera.poll() is not None:
                reason = f"{'、'.join(missing)} 断流超过 5 秒" if missing else "相机进程已退出"
                raise RuntimeError(f"{reason}，请检查原始包 {source}")
        elapsed = time.monotonic() - start
    finally:
        try:
            if writer is not None:
                writer.close()
        finally:
            stop_camera(camera)

    totals = "  ".join(f"{key} {n}" for key, n in counts.items())
    print(f"已录制 {elapsed:.1f} 秒。消息数  {totals}")
    if not all(counts.values()):
        raise RuntimeError(f"录制过短，有话题没有写入数据，请检查 {source}")
    if "左目" in counts and counts["左目"] != counts["右目"]:
        difference = abs(counts["左目"] - counts["右目"])
        print(f"提示：左右目相差 {difference} 帧，请检查时间戳配对情况。")
    return source, {topic: counts[label] for label, (topic, _) in streams.items()}


def bag_counts(path):
    # The ROS 1 reader is installed in the converter's virtual environment.
    reader = """
import json
from pathlib import Path
import sys
from rosbags.rosbag1 import Reader

with Reader(Path(sys.argv[1])) as bag:
    print(json.dumps({name: info.msgcount for name, info in bag.topics.items()}))
"""
    result = subprocess.run(
        [CONVERTER.with_name("python"), "-c", reader, path],
        stdout=subprocess.PIPE, text=True, check=True, start_new_session=True,
    )
    return json.loads(result.stdout)


def convert(source, expected_counts):
    destination = source.with_suffix(".bag")
    partial_bag = source.with_suffix(".partial.bag")
    print("正在转换为 ROS 1 .bag，请等待……", flush=True)
    try:
        subprocess.run(
            [CONVERTER, "--src", source, "--dst", partial_bag],
            check=True, start_new_session=True,
        )
        if bag_counts(partial_bag) != expected_counts:
            raise RuntimeError("转换后话题或消息数不一致")
        partial_bag.rename(destination)
    except (OSError, subprocess.CalledProcessError, ValueError, RuntimeError) as error:
        raise RuntimeError(
            f"转换或校验失败，原始包已保留。{error}\n"
            f"可重试\n{CONVERTER} --src {source} --dst {destination}"
        ) from error
    print(f"转换完成  {destination}")
    try:
        shutil.rmtree(source)
        print("话题和消息数校验通过，已删除本次 ROS 2 原始包。")
    except OSError as error:
        print(f"清理原始包失败，请检查 {source}。{error}", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description="录制 D435i 标定数据并转换为 ROS 1 .bag")
    parser.add_argument("mode", choices=MODES, help="纯双目、双目加 IMU 或静置 IMU")
    args = parser.parse_args()
    if not os.access(CONVERTER, os.X_OK):
        parser.error(f"缺少 {CONVERTER}，请按 D435i 标定说明安装 rosbags。")

    stopped = Event()

    def request_stop(signum, frame):
        stopped.set()

    signal.signal(signal.SIGINT, request_stop)
    signal.signal(signal.SIGTERM, request_stop)
    rclpy.init(args=[], signal_handler_options=SignalHandlerOptions.NO)
    try:
        node = rclpy.create_node("d435i_calibration_recorder")
        recording = record(node, args.mode, stopped)
    finally:
        rclpy.shutdown()
    if recording:
        convert(*recording)


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        sys.exit(f"标定录制失败。{error}")
