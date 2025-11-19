// Copyright 2025 SMBU PolarBear Robotics Team
// Licensed under the MIT License

#include "adaptive_detector/lighting_evaluator.hpp"

#include <opencv2/imgproc.hpp>

namespace rm_auto_aim
{

LightingEvaluator::LightingEvaluator() : downsample_ratio_(4), glare_threshold_(240) {}

LightingMetrics LightingEvaluator::evaluate(const cv::Mat & image)
{
  LightingMetrics metrics;

  // Fast brightness evaluation on downsampled image
  metrics.brightness_mean = evaluateBrightness(image);

  // Calculate brightness standard deviation (contrast)
  cv::Mat gray;
  cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
  cv::Mat downsampled;
  cv::resize(
    gray, downsampled, cv::Size(gray.cols / downsample_ratio_, gray.rows / downsample_ratio_));

  cv::Scalar mean, stddev;
  cv::meanStdDev(downsampled, mean, stddev);
  metrics.brightness_std = stddev[0];

  // Detect glare regions
  metrics.glare_blob_count = detectGlare(image);

  // Calculate composite quality score
  metrics.quality_score = calculateQualityScore(metrics);

  return metrics;
}

void LightingEvaluator::updateParams(int downsample_ratio, int glare_threshold)
{
  downsample_ratio_ = downsample_ratio;
  glare_threshold_ = glare_threshold;
}

double LightingEvaluator::evaluateBrightness(const cv::Mat & image)
{
  // Convert to grayscale
  cv::Mat gray;
  cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);

  // Downsample for faster computation (~0.2ms for 1280x1024 -> 320x256)
  cv::Mat downsampled;
  cv::resize(
    gray, downsampled, cv::Size(gray.cols / downsample_ratio_, gray.rows / downsample_ratio_));

  // Calculate mean brightness
  cv::Scalar mean = cv::mean(downsampled);
  return mean[0];
}

int LightingEvaluator::detectGlare(const cv::Mat & image)
{
  // Convert to grayscale
  cv::Mat gray;
  cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);

  // Downsample
  cv::Mat downsampled;
  cv::resize(
    gray, downsampled, cv::Size(gray.cols / downsample_ratio_, gray.rows / downsample_ratio_));

  // Threshold to find overexposed regions
  cv::Mat glare_mask;
  cv::threshold(downsampled, glare_mask, glare_threshold_, 255, cv::THRESH_BINARY);

  // Find connected components (blobs)
  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(glare_mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

  // Count significant glare blobs (area > 100 pixels in downsampled image)
  int glare_count = 0;
  for (const auto & contour : contours) {
    double area = cv::contourArea(contour);
    if (area > 100.0) {
      glare_count++;
    }
  }

  return glare_count;
}

double LightingEvaluator::calculateQualityScore(const LightingMetrics & metrics)
{
  // Simple heuristic quality score (0-1, higher is better)
  // Good lighting: moderate brightness (80-180), high contrast (std > 30), low glare

  double brightness_score = 1.0;
  if (metrics.brightness_mean < 80.0) {
    // Too dark
    brightness_score = metrics.brightness_mean / 80.0;
  } else if (metrics.brightness_mean > 180.0) {
    // Too bright
    brightness_score = 1.0 - (metrics.brightness_mean - 180.0) / 75.0;
    brightness_score = std::max(0.0, brightness_score);
  }

  double contrast_score = std::min(1.0, metrics.brightness_std / 50.0);

  double glare_score = 1.0;
  if (metrics.glare_blob_count > 0) {
    glare_score = 1.0 / (1.0 + metrics.glare_blob_count * 0.2);
  }

  // Weighted average
  return 0.5 * brightness_score + 0.3 * contrast_score + 0.2 * glare_score;
}

}  // namespace rm_auto_aim
