cmake_minimum_required(VERSION 3.8)
project(wheeltec_mic_aiui)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 14)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include_directories( /usr/include/alsa
                     ${CMAKE_CURRENT_LIST_DIR}/include
                     ${CMAKE_CURRENT_LIST_DIR}/src/utils
                     ${CMAKE_CURRENT_LIST_DIR}/src/jsoncpp)

install(DIRECTORY launch AIUI
  DESTINATION share/${PROJECT_NAME})

# find dependencies
find_package(ament_cmake REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(std_msgs REQUIRED)
find_package(serial REQUIRED)
find_package(ollama_ros_msgs REQUIRED)
find_package(wheeltec_mic_msg REQUIRED)

# uncomment the following section in order to fill in
# further dependencies manually.
# find_package(<dependency> REQUIRED)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  # 与 copyright/cpplint 同理:本包含第三方代码(jsoncpp 等),非 ament 代码风格
  set(ament_cmake_uncrustify_FOUND TRUE)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_trigger_rules test/test_trigger_rules.cpp)
  target_include_directories(test_trigger_rules PRIVATE include)
  ament_target_dependencies(test_trigger_rules rclcpp std_msgs)
endif()

file(GLOB_RECURSE SOURCE_FILE
        "src/*.cpp")

# 按架构选择 AIUI 库目录(arm64 = Jetson/Orin, x64/x86 = 台式机/工控机)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
  set(AIUI_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/libs/arm64")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64")
  set(AIUI_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/libs/x64")
else()
  set(AIUI_LIB_DIR "${CMAKE_CURRENT_LIST_DIR}/libs/x86")
endif()
link_directories(${AIUI_LIB_DIR})

add_executable(${PROJECT_NAME}  ${SOURCE_FILE})
ament_target_dependencies(${PROJECT_NAME} rclcpp std_msgs)
target_link_libraries(${PROJECT_NAME} aiui asound pthread stdc++)

add_executable(command_recognition  node/command_recognition.cpp)
ament_target_dependencies(command_recognition rclcpp rclcpp_action std_msgs wheeltec_mic_msg)

add_executable(wheeltec_mic node/wheeltec_mic.cpp node/ros2_service.cpp)
ament_target_dependencies(wheeltec_mic rclcpp std_msgs serial wheeltec_mic_msg)
target_link_libraries(wheeltec_mic -ljsoncpp)

add_executable(chat_service  node/chat_service.cpp)
ament_target_dependencies(chat_service rclcpp std_msgs ollama_ros_msgs wheeltec_mic_msg)

add_executable(motion_executor  node/motion_executor.cpp)
ament_target_dependencies(motion_executor rclcpp std_msgs wheeltec_mic_msg)

install(TARGETS
  ${PROJECT_NAME}
  command_recognition
  wheeltec_mic
  chat_service
  motion_executor
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

ament_package()
