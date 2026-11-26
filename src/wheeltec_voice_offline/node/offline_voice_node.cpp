#include <rclcpp/rclcpp.hpp>

int main(int argc, char ** argv) {
  rclcpp::init(argc, argv);
  auto node = rclcpp::Node::make_shared("offline_voice_node");
  RCLCPP_INFO(node->get_logger(), "wheeltec_voice_offline stub started");
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
