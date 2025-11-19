// Copyright 2025 SMBU PolarBear Robotics Team
// Licensed under the MIT License

#ifndef ADAPTIVE_DETECTOR__LIGHTING_EVALUATOR_HPP_
#define ADAPTIVE_DETECTOR__LIGHTING_EVALUATOR_HPP_

#include <opencv2/opencv.hpp>
#include <string>

namespace rm_auto_aim
{

/**
 * @brief Lighting quality metrics for detector selection
 */
struct LightingMetrics
{
  double brightness_mean;   // Mean brightness (0-255)
  double brightness_std;    // Standard deviation (contrast indicator)
  int glare_blob_count;     // Number of overexposed regions
  double quality_score;     // Composite quality score (0-1)

  std::string toString() const
  {
    char buffer[256];
    snprintf(
      buffer, sizeof(buffer),
      "brightness_mean=%.2f, brightness_std=%.2f, glare_blobs=%d, quality=%.3f", brightness_mean,
      brightness_std, glare_blob_count, quality_score);
    return std::string(buffer);
  }
};

/**
 * @brief Evaluates lighting conditions to select optimal detector
 */
class LightingEvaluator
{
public:
  LightingEvaluator();

  /**
   * @brief Evaluate lighting quality from image
   * @param image Input BGR image
   * @return Lighting metrics
   */
  LightingMetrics evaluate(const cv::Mat & image);

  /**
   * @brief Update evaluator parameters (hot-reloadable)
   * @param downsample_ratio Image downsample ratio for faster evaluation
   * @param glare_threshold Threshold for detecting overexposed pixels (0-255)
   */
  void updateParams(int downsample_ratio, int glare_threshold);

private:
  /**
   * @brief Fast brightness evaluation on downsampled image
   * @param image Input BGR image
   * @return Mean brightness (0-255)
   */
  double evaluateBrightness(const cv::Mat & image);

  /**
   * @brief Detect glare regions (overexposed areas)
   * @param image Input BGR image
   * @return Number of glare blobs
   */
  int detectGlare(const cv::Mat & image);

  /**
   * @brief Calculate composite quality score
   * @param metrics Lighting metrics
   * @return Quality score (0-1, higher is better)
   */
  double calculateQualityScore(const LightingMetrics & metrics);

  // Parameters (hot-reloadable)
  int downsample_ratio_;  // Downsample ratio for fast evaluation (default: 4)
  int glare_threshold_;   // Threshold for glare detection (default: 240)
};

}  // namespace rm_auto_aim

#endif  // ADAPTIVE_DETECTOR__LIGHTING_EVALUATOR_HPP_
