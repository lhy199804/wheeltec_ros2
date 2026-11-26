cmake_minimum_required(VERSION 3.16)
project(wheeltec_voice_offline)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)

add_executable(offline_voice_node node/offline_voice_node.cpp)
target_link_libraries(offline_voice_node rclcpp::rclcpp)

install(TARGETS offline_voice_node DESTINATION lib/${PROJECT_NAME})
ament_package()
