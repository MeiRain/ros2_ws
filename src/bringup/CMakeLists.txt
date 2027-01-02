cmake_minimum_required(VERSION 3.8)
project(bringup)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(tf2 REQUIRED)
find_package(tf2_ros REQUIRED)

add_executable(d435i_depth_cloud src/d435i_depth_cloud.cpp)
target_compile_features(d435i_depth_cloud PRIVATE cxx_std_17)
ament_target_dependencies(d435i_depth_cloud rclcpp sensor_msgs tf2 tf2_ros)

install(
  DIRECTORY d435i
  DESTINATION share/${PROJECT_NAME}/launch
  FILES_MATCHING PATTERN "*.launch.py"
  PATTERN "__pycache__" EXCLUDE
)

install(
  DIRECTORY launch
  DESTINATION share/${PROJECT_NAME}
  PATTERN "__pycache__" EXCLUDE
)

install(TARGETS d435i_depth_cloud DESTINATION lib/${PROJECT_NAME})
install(PROGRAMS scripts/d435i_depth_tf DESTINATION lib/${PROJECT_NAME})
install(PROGRAMS scripts/record_calibration.py
  DESTINATION lib/${PROJECT_NAME}
  RENAME record_calibration
)

ament_package()
