// Copyright 2025 SMBU PolarBear Robotics Team
// Licensed under the MIT License

#include "adaptive_detector/adaptive_detector_node.hpp"

#include <cv_bridge/cv_bridge.h>
#include <opencv2/opencv.hpp>
#include <chrono>

namespace rm_auto_aim
{

AdaptiveDetectorNode::AdaptiveDetectorNode(const rclcpp::NodeOptions & options)
: Node("adaptive_detector", options)
{
  RCLCPP_INFO(this->get_logger(), "Starting AdaptiveDetectorNode...");

  // Declare parameters
  this->declare_parameter("brightness_low_threshold", 50.0);
  this->declare_parameter("brightness_high_threshold", 200.0);
  this->declare_parameter("std_threshold", 30.0);
  this->declare_parameter("downsample_ratio", 4);
  this->declare_parameter("glare_threshold", 240);
  this->declare_parameter("debug", true);

  // Load parameters
  params_.brightness_low_threshold = this->get_parameter("brightness_low_threshold").as_double();
  params_.brightness_high_threshold = this->get_parameter("brightness_high_threshold").as_double();
  params_.std_threshold = this->get_parameter("std_threshold").as_double();
  params_.downsample_ratio = this->get_parameter("downsample_ratio").as_int();
  params_.glare_threshold = this->get_parameter("glare_threshold").as_int();
  params_.debug = this->get_parameter("debug").as_bool();

  // Initialize lighting evaluator
  lighting_evaluator_ = std::make_unique<LightingEvaluator>();
  lighting_evaluator_->updateParams(params_.downsample_ratio, params_.glare_threshold);

  // Initialize time
  last_time_ = this->now();
  last_detection_time_ = this->now();

  // Create subscriptions (async, no synchronizer)
  image_sub_ = this->create_subscription<sensor_msgs::msg::Image>(
    "/detector/image", rclcpp::SensorDataQoS(),
    std::bind(&AdaptiveDetectorNode::imageCallback, this, std::placeholders::_1));

  opencv_sub_ = this->create_subscription<auto_aim_interfaces::msg::Armors>(
    "/opencv/detector/armors", rclcpp::SensorDataQoS(),
    std::bind(&AdaptiveDetectorNode::opencvCallback, this, std::placeholders::_1));

  openvino_sub_ = this->create_subscription<auto_aim_interfaces::msg::Armors>(
    "/openvino/detector/armors", rclcpp::SensorDataQoS(),
    std::bind(&AdaptiveDetectorNode::openvinoCallback, this, std::placeholders::_1));

  // Create publishers
  armors_pub_ = this->create_publisher<auto_aim_interfaces::msg::Armors>(
    "/detector/armors", rclcpp::SensorDataQoS());

  if (params_.debug) {
    debug_img_pub_ = image_transport::create_publisher(this, "/adaptive_detector/debug_img");
  }

  // Parameter callback
  param_callback_handle_ = this->add_on_set_parameters_callback(
    std::bind(&AdaptiveDetectorNode::parametersCallback, this, std::placeholders::_1));

  RCLCPP_INFO(this->get_logger(), "AdaptiveDetectorNode initialized");
}

void AdaptiveDetectorNode::imageCallback(const sensor_msgs::msg::Image::ConstSharedPtr & msg)
{
  latest_image_ = msg;
  frame_count_++;

  // Evaluate lighting
  cv_bridge::CvImageConstPtr cv_ptr;
  try {
    cv_ptr = cv_bridge::toCvShare(msg, "bgr8");
  } catch (cv_bridge::Exception & e) {
    RCLCPP_ERROR(this->get_logger(), "cv_bridge exception: %s", e.what());
    return;
  }

  latest_metrics_ = lighting_evaluator_->evaluate(cv_ptr->image);
}

void AdaptiveDetectorNode::opencvCallback(const auto_aim_interfaces::msg::Armors::ConstSharedPtr & msg)
{
  latest_opencv_ = msg;

  // Update state based on OpenCV detection
  if (msg->armors.empty()) {
    opencv_miss_count_++;
  } else {
    opencv_miss_count_ = 0;
    last_detection_time_ = this->now();
  }

  updateSystemState();
  publishFusedResult();
}

void AdaptiveDetectorNode::openvinoCallback(const auto_aim_interfaces::msg::Armors::ConstSharedPtr & msg)
{
  latest_openvino_ = msg;

  if (!msg->armors.empty()) {
    last_detection_time_ = this->now();
  }
}

void AdaptiveDetectorNode::updateSystemState()
{
  auto time_since_detection = (this->now() - last_detection_time_).seconds();

  // State machine
  if (time_since_detection > 5.0) {
    // Target lost for >5 seconds
    current_state_ = SystemState::TARGET_LOST;
  } else if (opencv_miss_count_ >= 3 && latest_openvino_ && !latest_openvino_->armors.empty()) {
    // OpenCV missing but OpenVINO detecting
    current_state_ = SystemState::OPENVINO_PRIMARY;
  } else if (latest_opencv_ && !latest_opencv_->armors.empty()) {
    // OpenCV detecting, return to normal
    current_state_ = SystemState::NORMAL;
  }
}

int AdaptiveDetectorNode::getOpenvinoSamplingRate(double brightness)
{
  // Lighting-based dynamic sampling rate
  if (brightness > 150.0) {
    return 20;  // Normal light: every 20 frames (5 Hz)
  } else if (brightness > 80.0) {
    return 10;  // Medium light: every 10 frames (10 Hz)
  } else {
    return 5;   // Dark: every 5 frames (20 Hz)
  }
}

bool AdaptiveDetectorNode::shouldProcessOpenvino()
{
  int sampling_rate;

  switch (current_state_) {
    case SystemState::NORMAL:
      // Normal mode: lighting-based sampling
      sampling_rate = getOpenvinoSamplingRate(latest_metrics_.brightness_mean);
      return (frame_count_ % sampling_rate == 0);

    case SystemState::OPENVINO_PRIMARY:
      // OpenVINO primary: every 2 frames (50 Hz)
      return (frame_count_ % 2 == 0);

    case SystemState::TARGET_LOST:
      // Target lost: every 5 frames (20 Hz)
      return (frame_count_ % 5 == 0);

    default:
      return false;
  }
}

void AdaptiveDetectorNode::publishFusedResult()
{
  if (!latest_opencv_) return;

  // Calculate FPS
  auto current_time = this->now();
  double dt = (current_time - last_time_).seconds();
  if (dt > 0.0) {
    fps_ = 0.9 * fps_ + 0.1 * (1.0 / dt);
  }
  last_time_ = current_time;

  // Select result based on state
  auto_aim_interfaces::msg::Armors::SharedPtr result;

  switch (current_state_) {
    case SystemState::NORMAL:
      // Use OpenCV result
      result = std::make_shared<auto_aim_interfaces::msg::Armors>(*latest_opencv_);
      break;

    case SystemState::OPENVINO_PRIMARY:
      // Use OpenVINO if available, fallback to OpenCV
      if (latest_openvino_ && !latest_openvino_->armors.empty()) {
        result = std::make_shared<auto_aim_interfaces::msg::Armors>(*latest_openvino_);
      } else {
        result = std::make_shared<auto_aim_interfaces::msg::Armors>(*latest_opencv_);
      }
      break;

    case SystemState::TARGET_LOST:
      // Prefer OpenVINO in recovery, fallback to OpenCV
      if (latest_openvino_ && !latest_openvino_->armors.empty()) {
        result = std::make_shared<auto_aim_interfaces::msg::Armors>(*latest_openvino_);
      } else {
        result = std::make_shared<auto_aim_interfaces::msg::Armors>(*latest_opencv_);
      }
      break;
  }

  // Publish result
  armors_pub_->publish(*result);

  // Debug visualization
  if (params_.debug && latest_image_) {
    cv_bridge::CvImageConstPtr cv_ptr;
    try {
      cv_ptr = cv_bridge::toCvShare(latest_image_, "bgr8");
    } catch (cv_bridge::Exception & e) {
      return;
    }

    cv::Mat debug_img = cv_ptr->image.clone();

    // Determine mode string and color
    std::string mode_str;
    cv::Scalar mode_color;
    switch (current_state_) {
      case SystemState::NORMAL:
        mode_str = "OPENCV";
        mode_color = cv::Scalar(0, 255, 0);
        break;
      case SystemState::OPENVINO_PRIMARY:
        mode_str = "OPENVINO";
        mode_color = cv::Scalar(255, 0, 255);
        break;
      case SystemState::TARGET_LOST:
        mode_str = "RECOVERY";
        mode_color = cv::Scalar(0, 165, 255);
        break;
    }

    // Draw FPS and mode in top-right corner
    std::string fps_mode_text = cv::format("%.1f FPS | %s", fps_, mode_str.c_str());
    int baseline = 0;
    cv::Size text_size = cv::getTextSize(fps_mode_text, cv::FONT_HERSHEY_SIMPLEX, 0.8, 2, &baseline);
    int x_pos = debug_img.cols - text_size.width - 10;
    int y_pos = 35;

    // Draw background
    cv::rectangle(debug_img,
                  cv::Point(x_pos - 5, y_pos - text_size.height - 5),
                  cv::Point(x_pos + text_size.width + 5, y_pos + 5),
                  cv::Scalar(0, 0, 0), -1);

    // Draw text
    cv::putText(debug_img, fps_mode_text, cv::Point(x_pos, y_pos),
                cv::FONT_HERSHEY_SIMPLEX, 0.8, mode_color, 2);

    // Left side info
    int y_offset = 30;
    cv::putText(debug_img, "Adaptive Detector", cv::Point(10, y_offset),
                cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 255, 255), 2);

    y_offset += 30;
    cv::putText(debug_img, cv::format("Mode: %s", mode_str.c_str()), cv::Point(10, y_offset),
                cv::FONT_HERSHEY_SIMPLEX, 0.6, mode_color, 2);

    y_offset += 25;
    cv::putText(debug_img, cv::format("Brightness: %.1f", latest_metrics_.brightness_mean),
                cv::Point(10, y_offset), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);

    y_offset += 20;
    int sampling_rate = getOpenvinoSamplingRate(latest_metrics_.brightness_mean);
    cv::putText(debug_img, cv::format("OpenVINO: 1/%d frames", sampling_rate),
                cv::Point(10, y_offset), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);

    y_offset += 20;
    cv::putText(debug_img, cv::format("Armors: %zu", result->armors.size()),
                cv::Point(10, y_offset), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(255, 255, 255), 1);

    // Publish debug image
    sensor_msgs::msg::Image::SharedPtr debug_msg =
      cv_bridge::CvImage(latest_image_->header, "bgr8", debug_img).toImageMsg();
    debug_img_pub_.publish(debug_msg);
  }
}

rcl_interfaces::msg::SetParametersResult AdaptiveDetectorNode::parametersCallback(
  const std::vector<rclcpp::Parameter> & parameters)
{
  rcl_interfaces::msg::SetParametersResult result;
  result.successful = true;

  for (const auto & param : parameters) {
    if (param.get_name() == "brightness_low_threshold") {
      params_.brightness_low_threshold = param.as_double();
    } else if (param.get_name() == "brightness_high_threshold") {
      params_.brightness_high_threshold = param.as_double();
    } else if (param.get_name() == "downsample_ratio") {
      params_.downsample_ratio = param.as_int();
      lighting_evaluator_->updateParams(params_.downsample_ratio, params_.glare_threshold);
    } else if (param.get_name() == "glare_threshold") {
      params_.glare_threshold = param.as_int();
      lighting_evaluator_->updateParams(params_.downsample_ratio, params_.glare_threshold);
    } else if (param.get_name() == "debug") {
      params_.debug = param.as_bool();
    }
  }

  return result;
}

}  // namespace rm_auto_aim

#include "rclcpp_components/register_node_macro.hpp"
RCLCPP_COMPONENTS_REGISTER_NODE(rm_auto_aim::AdaptiveDetectorNode)
