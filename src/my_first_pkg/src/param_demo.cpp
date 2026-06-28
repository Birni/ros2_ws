// param_demo.cpp — Parameter mit Callback bei Änderung
#include <memory>
#include <string>
#include <vector>

#include "rclcpp/rclcpp.hpp"

class ParamDemo : public rclcpp::Node
{
public:
  ParamDemo() : Node("param_demo")
  {
    rcl_interfaces::msg::ParameterDescriptor greeting_desc;
    greeting_desc.description = "What the node says when greeting.";
    this->declare_parameter<std::string>("greeting", "Hello world!", greeting_desc);

    rcl_interfaces::msg::ParameterDescriptor rate_desc;
    rate_desc.description = "Logging period in milliseconds (50..5000).";
    rate_desc.integer_range.resize(1);
    rate_desc.integer_range[0].from_value = 50;
    rate_desc.integer_range[0].to_value = 5000;
    rate_desc.integer_range[0].step = 1;
    this->declare_parameter<int>("period_ms", 1000, rate_desc);

    period_ms_ = this->get_parameter("period_ms").as_int();
    greeting_ = this->get_parameter("greeting").as_string();

    timer_ = this->create_wall_timer(
      std::chrono::milliseconds(period_ms_),
      [this]() { RCLCPP_INFO(this->get_logger(), "%s", greeting_.c_str()); });

    param_cb_handle_ = this->add_on_set_parameters_callback(
      [this](const std::vector<rclcpp::Parameter> & params)
      -> rcl_interfaces::msg::SetParametersResult {
        rcl_interfaces::msg::SetParametersResult result;
        result.successful = true;
        for (const auto & p : params) {
          if (p.get_name() == "greeting") {
            greeting_ = p.as_string();
          } else if (p.get_name() == "period_ms") {
            if (p.as_int() < 100) {
              result.successful = false;
              result.reason = "period_ms must be at least 100";
              break;
            }
            period_ms_ = p.as_int();
            timer_->cancel();
            timer_ = this->create_wall_timer(
              std::chrono::milliseconds(period_ms_),
              [this]() { RCLCPP_INFO(this->get_logger(), "%s", greeting_.c_str()); });
          }
        }
        return result;
      });
  }

private:
  std::string greeting_;
  int period_ms_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::node_interfaces::OnSetParametersCallbackHandle::SharedPtr param_cb_handle_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<ParamDemo>());
  rclcpp::shutdown();
  return 0;
}
