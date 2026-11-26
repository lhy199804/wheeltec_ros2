#include <exception>
#include <memory>

#include <rclcpp/rclcpp.hpp>

#include "wheeltec_voice_offline/offline_voice_node.hpp"

int main(int argc, char ** argv) {
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<wheeltec_voice_offline::OfflineVoiceNode>();
    rclcpp::spin(node);
  } catch (const std::exception & e) {
    RCLCPP_FATAL(rclcpp::get_logger("offline_voice_node"), "startup failed: %s", e.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}
