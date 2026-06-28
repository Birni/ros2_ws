#include <chrono>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "my_first_pkg_msgs/msg/temperature.hpp"

using namespace std::chrono_literals;

class TemperaturePublisher : public rclcpp::Node
{
public:
  TemperaturePublisher() : Node("temperature_publisher")
  {
    publisher_ = this->create_publisher<my_first_pkg_msgs::msg::Temperature>("temperature", 10);
    timer_ = this->create_wall_timer(500ms, std::bind(&TemperaturePublisher::publish_temperature, this));
  }

private:
  void publish_temperature()
  {
    auto msg = my_first_pkg_msgs::msg::Temperature();
    msg.celsius = 21.5f;
    msg.covariance = 0.1f;
    publisher_->publish(msg);
    RCLCPP_INFO(this->get_logger(), "Published temperature: %.2f C", msg.celsius);
  }

  rclcpp::Publisher<my_first_pkg_msgs::msg::Temperature>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<TemperaturePublisher>());
  rclcpp::shutdown();
  return 0;
}
