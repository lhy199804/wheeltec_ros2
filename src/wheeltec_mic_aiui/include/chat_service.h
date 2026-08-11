#ifndef CHAT_H_
#define CHAT_H_

#include <iostream>
#include <chrono>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include "ollama_ros_msgs/srv/chat.hpp"
#include "wheeltec_mic_msg/msg/action_command.hpp"
#include <vector>

class  Chat_Node : public rclcpp::Node{
public:
    Chat_Node(const std::string &node_name,
        const rclcpp::NodeOptions &options);
    ~Chat_Node();
    void sendMessage(const std::string& message);
    void voice_words_Callback(const std_msgs::msg::String::SharedPtr msg);
    void response_callback(rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedFuture future);
    void publishReply(const std::string& text);
    void publishActions(const std::vector<std::string>& actions);

private:
    std::string tts_text;
    bool waiting_for_response_ = false;
    std::vector<std::string> welcome_patterns_;
    std::vector<std::string> talent_patterns_;
    std::vector<std::string> talent_actions_;
    std::string welcome_reply_;
    std::string talent_reply_;
    int max_reply_chars_ = 100;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr chat_words_pub;
    rclcpp::Publisher<wheeltec_mic_msg::msg::ActionCommand>::SharedPtr action_pub;
    rclcpp::Subscription<std_msgs::msg::String>::SharedPtr voice_words_sub;

    rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedPtr client_;
    std::string removeTags(const std::string& input);
};

#endif /* CHAT_H_ */