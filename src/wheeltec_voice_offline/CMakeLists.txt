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

# ---- sherpa-onnx ----
if(DEFINED ENV{SHERPA_ONNX_ROOT})
  set(SHERPA_ONNX_ROOT "$ENV{SHERPA_ONNX_ROOT}")
else()
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    set(_arch "linux-aarch64")
  else()
    set(_arch "linux-x64")
  endif()
  set(SHERPA_ONNX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/sherpa-onnx/${_arch}")
endif()

if(NOT EXISTS "${SHERPA_ONNX_ROOT}/include/sherpa-onnx/c-api/c-api.h")
  message(FATAL_ERROR
    "sherpa-onnx not found at ${SHERPA_ONNX_ROOT}. "
    "Run src/wheeltec_voice_offline/scripts/fetch_third_party.sh or set SHERPA_ONNX_ROOT.")
endif()

file(GLOB SHERPA_SHARED_LIBS CONFIGURE_DEPENDS "${SHERPA_ONNX_ROOT}/lib/*.so*")
if(NOT SHERPA_SHARED_LIBS)
  message(FATAL_ERROR "no sherpa-onnx shared libraries under ${SHERPA_ONNX_ROOT}/lib")
endif()

set(CMAKE_BUILD_RPATH "${SHERPA_ONNX_ROOT}/lib")
set(CMAKE_INSTALL_RPATH "${SHERPA_ONNX_ROOT}/lib")
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

# ---- core library (no ROS dependency) ----
add_library(voice_core STATIC
  src/audio_util.cpp
  src/utterance_filter.cpp
  src/voice_state_machine.cpp
  src/greeting_player.cpp
  src/alsa_capture.cpp
  src/alsa_playback.cpp
  src/asr_engine.cpp
  src/tts_engine.cpp
)
target_include_directories(voice_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
  "${SHERPA_ONNX_ROOT}/include"
)
target_link_libraries(voice_core PUBLIC
  Threads::Threads ${ALSA_LIBRARY} ${SHERPA_SHARED_LIBS}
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

ament_add_gtest(test_asr_engine test/test_asr_engine.cpp)
target_link_libraries(test_asr_engine voice_core)

ament_add_gtest(test_tts_engine test/test_tts_engine.cpp)
target_link_libraries(test_tts_engine voice_core)

# ---- tools ----
add_executable(asr_file_test tools/asr_file_test.cpp)
target_link_libraries(asr_file_test voice_core)
target_compile_options(asr_file_test PRIVATE -Wall -Wextra)

add_executable(tts_file_test tools/tts_file_test.cpp)
target_link_libraries(tts_file_test voice_core)
target_compile_options(tts_file_test PRIVATE -Wall -Wextra)

install(TARGETS asr_file_test tts_file_test DESTINATION lib/${PROJECT_NAME})

install(DIRECTORY assets DESTINATION share/${PROJECT_NAME}
  FILES_MATCHING PATTERN "*.pcm")

ament_package()
