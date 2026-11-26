cmake_minimum_required(VERSION 3.16)
project(wheeltec_voice_offline)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

find_package(ament_cmake REQUIRED)
# rclcpp/std_msgs/ament_index_cpp: enabled in Task 7 (ROS node)
find_package(ament_cmake_gtest REQUIRED)
find_package(Threads REQUIRED)

# ALSA (libasound2-dev)
find_library(ALSA_LIBRARY asound REQUIRED)
# sherpa-onnx detection/libs/RPATH: enabled in Task 5

# ---- core library (no ROS dependency) ----
add_library(voice_core STATIC
  src/audio_util.cpp
  src/utterance_filter.cpp
  src/voice_state_machine.cpp
  src/greeting_player.cpp
  src/alsa_capture.cpp
  src/alsa_playback.cpp
)
target_include_directories(voice_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)
target_link_libraries(voice_core PUBLIC
  Threads::Threads ${ALSA_LIBRARY}
)
target_compile_options(voice_core PRIVATE -Wall -Wextra)

# ---- tests ----
ament_add_gtest(test_audio_util test/test_audio_util.cpp)
target_link_libraries(test_audio_util voice_core)

ament_add_gtest(test_utterance_filter test/test_utterance_filter.cpp)
target_link_libraries(test_utterance_filter voice_core)

ament_add_gtest(test_voice_state_machine test/test_voice_state_machine.cpp)
target_link_libraries(test_voice_state_machine voice_core)

ament_add_gtest(test_greeting_player test/test_greeting_player.cpp)
target_link_libraries(test_greeting_player voice_core)

ament_package()
