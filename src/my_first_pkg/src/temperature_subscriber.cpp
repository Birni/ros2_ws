#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "my_first_pkg_msgs/msg/temperature.hpp"

class TemperatureSubscriber : public rclcpp::Node
{
public:
  TemperatureSubscriber() : Node("temperature_subscriber")
  {
    subscription_ = this->create_subscription<my_first_pkg_msgs::msg::Temperature>(
      "temperature", 10,
      [this](const my_first_pkg_msgs::msg::Temperature & msg) {
        RCLCPP_INFO(this->get_logger(), "Received temperature: %.2f C", msg.celsius);
      });
  }

private:
  rclcpp::Subscription<my_first_pkg_msgs::msg::Temperature>::SharedPtr subscription_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<TemperatureSubscriber>());
  rclcpp::shutdown();
  return 0;
}
