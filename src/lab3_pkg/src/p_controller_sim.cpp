#include <algorithm>
#include <cmath>
#include <deque>
#include <fstream>
#include <iomanip>
#include <memory>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "std_msgs/msg/float64.hpp"

class PControllerSimNode : public rclcpp::Node
{
public:
  PControllerSimNode() : Node("p_controller_sim")
  {
    kp_ = declare_parameter<double>("kp", 5.0);
    period_ms_ = declare_parameter<int>("period_ms", 50);
    a_max_ = declare_parameter<double>("a_max", 0.5);
    x_target_ = declare_parameter<double>("x_target", 0.05);
    dt_act_ms_ = declare_parameter<int>("dt_actuation_ms", 100);
    dt_fb_ms_ = declare_parameter<int>("dt_feedback_ms", 50);
    use_predictor_ = declare_parameter<bool>("use_predictor", false);
    sim_duration_s_ = declare_parameter<double>("sim_duration_s", 4.0);
    csv_path_ = declare_parameter<std::string>("csv_path", "p_controller_out.csv");

    pos_pub_ = create_publisher<std_msgs::msg::Float64>("joint/position", 10);
    vel_pub_ = create_publisher<std_msgs::msg::Float64>("joint/velocity", 10);

    run_simulation();
  }

private:
  void run_simulation()
  {
    const double dt_sim = 0.005;  // 5 мс крок інтегрування фізики суглоба
    const int steps_per_T = std::max(1, static_cast<int>(std::lround((period_ms_ / 1000.0) / dt_sim)));
    const int n_act = static_cast<int>(std::lround((dt_act_ms_ / 1000.0) / dt_sim));
    const int n_fb = static_cast<int>(std::lround((dt_fb_ms_ / 1000.0) / dt_sim));
    const double dt_loop = (dt_act_ms_ + dt_fb_ms_) / 1000.0;

    std::deque<double> act_buf(static_cast<size_t>(n_act + 1), 0.0);
    std::deque<double> fb_x_buf(static_cast<size_t>(n_fb + 1), 0.0);
    std::deque<double> fb_v_buf(static_cast<size_t>(n_fb + 1), 0.0);

    double x = 0.0;
    double v = 0.0;
    double v_cmd = 0.0;
    double max_x = 0.0;

    std::ofstream csv(csv_path_);
    csv << "t,x,v,v_cmd\n";
    csv << std::fixed << std::setprecision(6);

    const int n_steps = static_cast<int>(std::lround(sim_duration_s_ / dt_sim));
    for (int k = 0; k <= n_steps; ++k) {
      const double t = k * dt_sim;

      fb_x_buf.push_back(x);
      fb_x_buf.pop_front();
      fb_v_buf.push_back(v);
      fb_v_buf.pop_front();

      const double x_meas = fb_x_buf.front();
      const double v_meas = fb_v_buf.front();

      // Цифровий регулятор працює з періодом квантування T
      if (k % steps_per_T == 0) {
        double error = 0.0;
        if (use_predictor_) {
          const double x_pred = x_meas + v_meas * dt_loop;
          error = x_target_ - x_pred;
        } else {
          error = x_target_ - x_meas;
        }
        v_cmd = kp_ * error;
      }

      act_buf.push_back(v_cmd);
      act_buf.pop_front();
      const double v_ref = act_buf.front();

      csv << t << "," << x << "," << v << "," << v_ref << "\n";
      max_x = std::max(max_x, x);

      if (k % steps_per_T == 0) {
        std_msgs::msg::Float64 msg_x, msg_v;
        msg_x.data = x;
        msg_v.data = v;
        pos_pub_->publish(msg_x);
        vel_pub_->publish(msg_v);
      }

      // Інтегрування руху з обмеженням прискорення/гальмування a_max
      const double a_req = (v_ref - v) / dt_sim;
      const double a = std::clamp(a_req, -a_max_, a_max_);
      x += v * dt_sim + 0.5 * a * dt_sim * dt_sim;
      v += a * dt_sim;
    }

    const double overshoot_pct = (max_x - x_target_) / x_target_ * 100.0;
    RCLCPP_INFO(
      get_logger(),
      "Симуляцію завершено: Kp=%.1f, T=%dмс, dt_act=%dмс, dt_fb=%dмс, predictor=%s | "
      "max_x=%.5f рад, перерегулювання=%.2f%% | CSV: %s",
      kp_, period_ms_, dt_act_ms_, dt_fb_ms_,
      use_predictor_ ? "ON" : "OFF", max_x, overshoot_pct, csv_path_.c_str());
  }

  double kp_;
  int period_ms_;
  double a_max_;
  double x_target_;
  int dt_act_ms_;
  int dt_fb_ms_;
  bool use_predictor_;
  double sim_duration_s_;
  std::string csv_path_;

  rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr pos_pub_;
  rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr vel_pub_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<PControllerSimNode>();
  rclcpp::shutdown();
  return 0;
}
