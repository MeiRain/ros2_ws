#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/image_encodings.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "sensor_msgs/msg/point_cloud2.hpp"
#include "sensor_msgs/point_cloud2_iterator.hpp"
#include "tf2/LinearMath/Transform.hpp"
#include "tf2_ros/buffer.hpp"
#include "tf2_ros/transform_listener.hpp"

class D435iDepthCloud : public rclcpp::Node
{
public:
  D435iDepthCloud()
  : Node("d435i_depth_cloud"), tf_buffer_(get_clock()), tf_listener_(tf_buffer_, this, false)
  {
    cloud_publisher_ = create_publisher<sensor_msgs::msg::PointCloud2>(
      "/d435i/depth/cloud", rclcpp::SensorDataQoS().keep_last(1));
    camera_info_subscription_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      "/d435i/depth/camera_info", rclcpp::SensorDataQoS(),
      [this](sensor_msgs::msg::CameraInfo::ConstSharedPtr info) {camera_info_ = info;});
    timer_ = create_wall_timer(std::chrono::milliseconds(200), [this]() {publish_cloud();});
  }

private:
  void store_depth_frame(sensor_msgs::msg::Image::ConstSharedPtr image)
  {
    depth_frames_.push_back(image);
    if (depth_frames_.size() > 24) {
      depth_frames_.pop_front();
    }
  }

  void publish_cloud()
  {
    if (cloud_publisher_->get_subscription_count() == 0) {
      depth_subscription_.reset();
      depth_frames_.clear();
      return;
    }
    if (!depth_subscription_) {
      depth_subscription_ = create_subscription<sensor_msgs::msg::Image>(
        "/d435i/depth/image_rect_raw", rclcpp::SensorDataQoS(),
        [this](sensor_msgs::msg::Image::ConstSharedPtr image) {store_depth_frame(image);});
      return;
    }
    if (depth_frames_.empty() || !camera_info_ ||
      camera_info_->p[0] <= 0 || camera_info_->p[5] <= 0)
    {
      return;
    }

    const auto & info = *camera_info_;
    try {
      const auto latest_tf = tf_buffer_.lookupTransform("world", info.header.frame_id, tf2::TimePointZero);
      const rclcpp::Time latest_stamp(latest_tf.header.stamp);
      // VINS 优化结束后才发布位姿，选一帧已有对应 TF 的深度图。
      const auto selected = std::find_if(
        depth_frames_.rbegin(), depth_frames_.rend(),
        [&latest_stamp](const sensor_msgs::msg::Image::ConstSharedPtr & image) {
          return rclcpp::Time(image->header.stamp) <= latest_stamp;
        });
      if (selected == depth_frames_.rend()) {
        return;
      }
      const auto image = *selected;
      depth_frames_.erase(depth_frames_.begin(), selected.base());
      if (image->encoding != sensor_msgs::image_encodings::TYPE_16UC1 ||
        image->header.frame_id != info.header.frame_id ||
        image->width != info.width || image->height != info.height ||
        image->step < static_cast<std::size_t>(image->width) * 2 ||
        image->data.size() < static_cast<std::size_t>(image->step) * image->height)
      {
        return;
      }

      const auto pose = tf_buffer_.lookupTransform(
        "world", info.header.frame_id, rclcpp::Time(image->header.stamp)).transform;
      const tf2::Transform world_from_camera(
        tf2::Quaternion(pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w),
        tf2::Vector3(pose.translation.x, pose.translation.y, pose.translation.z));
      cloud_publisher_->publish(make_cloud(*image, info, world_from_camera));
    } catch (const tf2::TransformException &) {
      // 深度帧尚无可用位姿，等下一轮。
    }
  }

  static sensor_msgs::msg::PointCloud2 make_cloud(
    const sensor_msgs::msg::Image & image, const sensor_msgs::msg::CameraInfo & info,
    const tf2::Transform & world_from_camera)
  {
    constexpr std::size_t max_points = 2500;
    const std::size_t pixels = static_cast<std::size_t>(image.width) * image.height;
    const auto stride = static_cast<std::size_t>(std::max(1.0, std::ceil(
      std::sqrt(static_cast<double>(pixels) / max_points))));

    sensor_msgs::msg::PointCloud2 cloud;
    cloud.header = image.header;
    cloud.header.frame_id = "world";
    cloud.height = 1;
    cloud.is_dense = true;
    sensor_msgs::PointCloud2Modifier modifier(cloud);
    using sensor_msgs::msg::PointField;
    modifier.setPointCloud2Fields(
      3, "x", 1, PointField::FLOAT32, "y", 1, PointField::FLOAT32, "z", 1, PointField::FLOAT32);
    modifier.resize(max_points);
    sensor_msgs::PointCloud2Iterator<float> x(cloud, "x"), y(cloud, "y"), z(cloud, "z");

    std::size_t points = 0;
    for (std::size_t row = 0; row < image.height && points < max_points; row += stride) {
      for (std::size_t col = 0; col < image.width && points < max_points; col += stride) {
        const auto * pixel = image.data.data() + row * image.step + col * 2;
        const std::uint16_t depth_mm = image.is_bigendian ?
          (pixel[0] << 8) | pixel[1] : (pixel[1] << 8) | pixel[0];
        if (depth_mm < 250 || depth_mm > 4500) {
          continue;
        }
        const double depth = depth_mm * 0.001;
        const auto point = world_from_camera * tf2::Vector3(
          (col - info.p[2]) * depth / info.p[0], (row - info.p[6]) * depth / info.p[5], depth);
        *x = static_cast<float>(point.x());
        *y = static_cast<float>(point.y());
        *z = static_cast<float>(point.z());
        ++x;
        ++y;
        ++z;
        ++points;
      }
    }
    modifier.resize(points);
    return cloud;
  }

  tf2_ros::Buffer tf_buffer_;
  tf2_ros::TransformListener tf_listener_;
  std::deque<sensor_msgs::msg::Image::ConstSharedPtr> depth_frames_;
  sensor_msgs::msg::CameraInfo::ConstSharedPtr camera_info_;
  rclcpp::Publisher<sensor_msgs::msg::PointCloud2>::SharedPtr cloud_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_subscription_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr depth_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<D435iDepthCloud>());
  rclcpp::shutdown();
  return 0;
}
