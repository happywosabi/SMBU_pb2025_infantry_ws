// Copyright 2025 SMBU PolarBear Robotics Team
// Licensed under the MIT License

#ifndef ADAPTIVE_DETECTOR__ADAPTIVE_DETECTOR_NODE_HPP_
#define ADAPTIVE_DETECTOR__ADAPTIVE_DETECTOR_NODE_HPP_

#include <memory>
#include <string>

#include "adaptive_detector/lighting_evaluator.hpp"
#include "auto_aim_interfaces/msg/armors.hpp"
#include "image_transport/image_transport.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"

namespace rm_auto_aim
{

/**
 * @brief System state for adaptive sampling
 */
enum class SystemState
{
  NORMAL,          // Normal lighting, OpenCV primary
  OPENVINO_PRIMARY, // OpenCV missing, OpenVINO primary
  TARGET_LOST      // Target lost, recovery mode
};

/**
 * @brief Adaptive detector node with asynchronous processing and frame skipping
 */
class AdaptiveDetectorNode : public rclcpp::Node
{
public:
  explicit AdaptiveDetectorNode(const rclcpp::NodeOptions & options);

private:
  // Async callbacks
  void imageCallback(const sensor_msgs::msg::Image::ConstSharedPtr & msg);
  void opencvCallback(const auto_aim_interfaces::msg::Armors::ConstSharedPtr & msg);
  void openvinoCallback(const auto_aim_interfaces::msg::Armors::ConstSharedPtr & msg);

  // State management
  void updateSystemState();
  int getOpenvinoSamplingRate(double brightness);
  bool shouldProcessOpenvino();

  // Result fusion
  void publishFusedResult();

  // Parameter callback
  rcl_interfaces::msg::SetParametersResult parametersCallback(
    const std::vector<rclcpp::Parameter> & parameters);

  // Lighting evaluator
  std::unique_ptr<LightingEvaluator> lighting_evaluator_;

  // Subscriptions
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub_;
  rclcpp::Subscription<auto_aim_interfaces::msg::Armors>::SharedPtr opencv_sub_;
  rclcpp::Subscription<auto_aim_interfaces::msg::Armors>::SharedPtr openvino_sub_;

  // Publishers
  rclcpp::Publisher<auto_aim_interfaces::msg::Armors>::SharedPtr armors_pub_;
  image_transport::Publisher debug_img_pub_;

  // Cached results
  sensor_msgs::msg::Image::ConstSharedPtr latest_image_;
  auto_aim_interfaces::msg::Armors::ConstSharedPtr latest_opencv_;
  auto_aim_interfaces::msg::Armors::ConstSharedPtr latest_openvino_;
  LightingMetrics latest_metrics_;

  // State tracking
  SystemState current_state_{SystemState::NORMAL};
  int frame_count_{0};
  int opencv_miss_count_{0};
  rclcpp::Time last_detection_time_;
  rclcpp::Time last_time_;
  double fps_{0.0};

  // Parameters
  struct Params
  {
    double brightness_low_threshold{50.0};
    double brightness_high_threshold{200.0};
    double std_threshold{30.0};
    int downsample_ratio{4};
    int glare_threshold{240};
    bool debug{true};
  } params_;

  OnSetParametersCallbackHandle::SharedPtr param_callback_handle_;
};

}  // namespace rm_auto_aim

#endif  // ADAPTIVE_DETECTOR__ADAPTIVE_DETECTOR_NODE_HPP_
