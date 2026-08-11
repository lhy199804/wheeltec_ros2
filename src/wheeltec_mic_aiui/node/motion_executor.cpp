#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include "wheeltec_mic_msg/msg/action_command.hpp"

/**************************************************************************
动作执行器骨架：订阅 action_command，第一阶段仅记录并反馈状态。
后续接入底盘（MotionControl → /cmd_vel）或机械臂时在此扩展执行逻辑。
**************************************************************************/
class MotionExecutor : public rclcpp::Node {
public:
    MotionExecutor() : rclcpp::Node("motion_executor") {
        action_sub_ = this->create_subscription<wheeltec_mic_msg::msg::ActionCommand>(
            "action_command", 10,
            [this](const wheeltec_mic_msg::msg::ActionCommand::SharedPtr msg) {
                RCLCPP_INFO(this->get_logger(),
                            "[motion_executor] action=%s duration_ms=%d (interface reserved)",
                            msg->action_name.c_str(), msg->duration_ms);
                std_msgs::msg::String status;
                status.data = msg->action_name + ":started";
                status_pub_->publish(status);
            });
        status_pub_ = this->create_publisher<std_msgs::msg::String>("action_status", 10);
        RCLCPP_INFO(this->get_logger(), "motion_executor started");
    }

private:
    rclcpp::Subscription<wheeltec_mic_msg::msg::ActionCommand>::SharedPtr action_sub_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr status_pub_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<MotionExecutor>());
    rclcpp::shutdown();
    return 0;
}
