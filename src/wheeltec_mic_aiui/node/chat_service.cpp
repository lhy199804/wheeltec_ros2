#include "chat_service.h"
#include "trigger_rules.h"

/**************************************************************************
函数功能：识别结果sub回调函数
**************************************************************************/
void Chat_Node::voice_words_Callback(const std_msgs::msg::String::SharedPtr msg){
    std::string chat_text = msg->data;    //取传入数据

    // ① 规则快速路径：固定话术直接回复，不调 LLM（秒回）
    if (trigger_rules::containsAny(chat_text, welcome_patterns_)) {
        publishReply(welcome_reply_);
        RCLCPP_INFO(this->get_logger(), "[fast-path] welcome: %s", chat_text.c_str());
        return;
    }
    if (trigger_rules::containsAny(chat_text, talent_patterns_)) {
        publishReply(talent_reply_);
        publishActions(talent_actions_);
        RCLCPP_INFO(this->get_logger(), "[fast-path] talent: %s", chat_text.c_str());
        return;
    }

    // ② 泛化问答：上一轮 LLM 回复未完成时忽略新输入，避免并发调用
    if (waiting_for_response_) {
        RCLCPP_INFO(this->get_logger(), "Busy, ignore input: %s", chat_text.c_str());
        return;
    }
    sendMessage(chat_text);
}

/**************************************************************************
函数功能：对话服务请求发送
**************************************************************************/
void Chat_Node::sendMessage(const std::string& message) {
    auto request = std::make_shared<ollama_ros_msgs::srv::Chat::Request>();
    request->content = message;
    waiting_for_response_ = true;
    std::cout << "正在思索整理中..." << std::endl;
    // 使用回调处理响应，不保存 future
    client_->async_send_request(
        request,
        [this](rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedFuture future) {
            this->response_callback(future);
        }
    );
}

/**************************************************************************
函数功能：对话服务response处理
**************************************************************************/
void Chat_Node::response_callback(rclcpp::Client<ollama_ros_msgs::srv::Chat>::SharedFuture future) {
    try {
        auto response = future.get();
        if (response) {
            std::string rmText = removeTags(response->content);
            publishReply(rmText);
            waiting_for_response_ = false;
        }
    } catch (const std::exception& e) {
        RCLCPP_ERROR(this->get_logger(), "Error processing response: %s", e.what());
        waiting_for_response_ = false;
    }
}

/**************************************************************************
函数功能：发布对话文本（截断到 max_reply_chars 字）
**************************************************************************/
void Chat_Node::publishReply(const std::string& text) {
    std::string trimmed = text;
    if (max_reply_chars_ > 0 && (int)trimmed.size() > max_reply_chars_) {
        trimmed = trimmed.substr(0, max_reply_chars_);
    }
    std::cout << trimmed << std::endl;
    std_msgs::msg::String result_text;
    result_text.data = trimmed;
    chat_words_pub->publish(result_text);
}

/**************************************************************************
函数功能：发布动作指令序列
**************************************************************************/
void Chat_Node::publishActions(const std::vector<std::string>& actions) {
    for (const auto& name : actions) {
        wheeltec_mic_msg::msg::ActionCommand cmd;
        cmd.action_name = name;
        cmd.duration_ms = 0;
        action_pub->publish(cmd);
        RCLCPP_INFO(this->get_logger(), "[action] %s", name.c_str());
    }
}

/**************************************************************************
函数功能：移除think标签
**************************************************************************/
std::string Chat_Node::removeTags(const std::string& input) {
    std::string result = input;
    size_t start_pos = 0;

    // 循环查找并移除 <think> 和 </think> 及其之间的内容
    while ((start_pos = result.find("<think>", start_pos)) != std::string::npos) {
        size_t end_pos = result.find("</think>", start_pos);
        if (end_pos == std::string::npos) {
            // 如果没有找到对应的结束标签，直接返回结果
            break;
        }
        // 计算需要移除的部分长度
        size_t length_to_remove = end_pos - start_pos + strlen("</think>");
        result.erase(start_pos, length_to_remove);
        // 更新搜索起点
        start_pos = start_pos;
    }
    return result;
}

Chat_Node::Chat_Node(const std::string &node_name,
    const rclcpp::NodeOptions &options) : rclcpp::Node(node_name, options){
    RCLCPP_INFO(this->get_logger(),"%s node init!\n",node_name.c_str());

    /***参数声明与读取（规则快速路径）***/
    this->declare_parameter<std::vector<std::string>>(
        "welcome_patterns", {"欢迎下领导", "欢迎领导", "欢迎莅临", "欢迎"});
    this->declare_parameter<std::vector<std::string>>(
        "talent_patterns", {"展示才艺", "开始表演", "表演一下", "才艺"});
    this->declare_parameter<std::string>(
        "welcome_reply",
        "尊敬的领导您好！我是星刃-V2，您的专属解说员。天气炎热，辛苦您莅临指导，请随我参观。");
    this->declare_parameter<std::string>(
        "talent_reply",
        "看我操作，接下来我将给大家展示抓苹果、递矿泉水、工件分拣。");
    this->declare_parameter<std::vector<std::string>>(
        "talent_actions", {"grab_apple", "pass_water", "sort_workpiece"});
    this->declare_parameter<int>("max_reply_chars", 100);

    welcome_patterns_ = this->get_parameter("welcome_patterns").as_string_array();
    talent_patterns_  = this->get_parameter("talent_patterns").as_string_array();
    talent_actions_   = this->get_parameter("talent_actions").as_string_array();
    welcome_reply_    = this->get_parameter("welcome_reply").as_string();
    talent_reply_     = this->get_parameter("talent_reply").as_string();
    max_reply_chars_  = this->get_parameter("max_reply_chars").as_int();

    /***服务客户端创建***/
    client_ = this->create_client<ollama_ros_msgs::srv::Chat>("chat_service");
    /***对话文本话题发布者创建***/
    chat_words_pub = this->create_publisher<std_msgs::msg::String>("feedback_words",10);
    /***动作指令话题发布者创建***/
    action_pub = this->create_publisher<wheeltec_mic_msg::msg::ActionCommand>("action_command",10);
    /***识别结果话题订阅者创建***/
    voice_words_sub = this->create_subscription<std_msgs::msg::String>(
        "voice_words",10,std::bind(&Chat_Node::voice_words_Callback,this,std::placeholders::_1));

    // 等待服务可用
    while (!client_->wait_for_service(std::chrono::seconds(1))) {
        if (!rclcpp::ok()) {
            RCLCPP_ERROR(this->get_logger(), "Interrupted while waiting for service.");
            return;
        }
        RCLCPP_INFO(this->get_logger(), "Service not available, waiting again...");
    }

    RCLCPP_INFO(this->get_logger(), "Chat Client Node initialized");
}

Chat_Node::~Chat_Node(){
    RCLCPP_INFO(this->get_logger(),"Chat_Node over!\n");
}


int main(int argc, char** argv)
{
    rclcpp::init(argc,argv);
    auto node = std::make_shared<Chat_Node>("chat_node",rclcpp::NodeOptions());
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
