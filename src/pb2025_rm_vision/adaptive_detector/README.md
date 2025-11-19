# Adaptive Detector - Lighting-Adaptive Fusion Detection System

## Overview

The `adaptive_detector` package implements a high-performance adaptive fusion detection system that intelligently combines OpenCV (traditional CV) and OpenVINO (YOLO-based deep learning) armor detectors with **asynchronous processing and frame skipping** for optimal performance across varying lighting conditions.

**Key Features:**
- ✅ **High-speed asynchronous processing** - ~100 FPS (OpenCV speed), no synchronization bottleneck
- ✅ **Adaptive frame skipping** - OpenVINO sampling rate adjusts based on lighting (5-20 Hz)
- ✅ **Intelligent state machine** - Automatic mode switching based on detection success
- ✅ **Lighting-driven optimization** - Dynamic sampling rate in dark/medium/bright conditions
- ✅ **Target loss recovery** - Automatic recovery mode when target is lost
- ✅ **Hot-reloadable parameters** - Adjust thresholds without restart
- ✅ **Real-time FPS display** - Visual feedback in RViz debug image

## Architecture

### Asynchronous Processing Flow

```
Camera Image (100 Hz)
    |
    ├─────> OpenCV Detector (Every frame, ~100 Hz)
    |           └──> Immediate publish to fusion
    |
    ├─────> OpenVINO Detector (Frame skipping based on state)
    |           └──> Cached result used by fusion
    |
    └─────> Lighting Evaluator (~0.5ms)
                └──> Dynamic sampling rate calculation

Adaptive Fusion Node (Async callbacks)
    ├─ OpenCV callback: Update state, publish immediately
    ├─ OpenVINO callback: Cache result
    └─ State machine: Select best result
            └──> /detector/armors (100 Hz) ────> Tracker
```

### System States

| State | Trigger | OpenCV Rate | OpenVINO Rate | Output Priority |
|-------|---------|-------------|---------------|-----------------|
| **NORMAL** | Default, OpenCV detecting | Every frame (100 Hz) | 5-20 Hz (lighting-based) | OpenCV |
| **OPENVINO_PRIMARY** | OpenCV misses 3x, OpenVINO detects | Every frame (100 Hz) | Every 2 frames (50 Hz) | OpenVINO |
| **TARGET_LOST** | No detection >5 seconds | Every frame (100 Hz) | Every 5 frames (20 Hz) | OpenVINO preferred |

### Lighting-Based Sampling Rate

| Brightness | Condition | OpenVINO Sampling | Reason |
|------------|-----------|-------------------|--------|
| > 150 | Normal light | Every 20 frames (5 Hz) | OpenCV sufficient, minimal overhead |
| 80-150 | Medium light | Every 10 frames (10 Hz) | Moderate monitoring |
| < 80 | Dark | Every 5 frames (20 Hz) | OpenVINO advantage, higher sampling |

## Installation & Build

```bash
# Navigate to workspace
cd ~/pb2025_infantry_ws

# Build the package
colcon build --packages-select adaptive_detector --symlink-install

# Source the workspace
source install/setup.bash
```

## Usage

### Recommended: Launch via Main Bringup (Integrated)

```bash
# Launch full system with adaptive fusion
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True
```

This launches the complete system including serial communication, vision, and tracker.

### Alternative: Launch Standalone Adaptive Fusion System

```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

**Launch Arguments:**
- `params_file`: Path to main node_params.yaml (default: from pb2025_infantry_bringup)
- `adaptive_params_file`: Path to adaptive_detector.yaml (default: from adaptive_detector)
- `use_sim_time`: Use simulation clock (default: false)
- `use_hik_camera`: Launch camera driver (default: True)
- `use_respawn`: Auto-restart crashed nodes (default: False)
- `use_rviz`: Launch RViz for visualization (default: False)
- `rviz_config_file`: Path to RViz config file (default: vision_default_view.rviz)
- `use_robot_state_pub`: Start robot_state_publisher for TF tree (default: True)
- `robot_name`: Robot URDF model name (default: pb2025_infantry_robot)
- `log_level`: ROS log level (default: info)

**Important:** The launch file includes `robot_state_publisher` and `joint_state_publisher` to provide the TF tree required for RViz visualization. If you see RViz message filter errors, ensure `use_robot_state_pub:=True` (default).

### Example: Launch with Custom Parameters

```bash
# Launch with RViz enabled
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_rviz:=True

# Launch without camera, with RViz and debug logging
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_rviz:=True \
  log_level:=debug

# Launch for rosbag playback with RViz
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_sim_time:=True \
  use_rviz:=True
```

### Standalone Adaptive Detector Node

If you already have both detectors running, launch only the fusion node:

```bash
ros2 launch adaptive_detector adaptive_detector_launch.py
```

## System Diagnostics

### Quick Health Check

Run the diagnostic script to verify all components are working:

```bash
./src/pb2025_rm_vision/adaptive_detector/scripts/diagnose_system.sh
```

This checks:
- ✓ All ROS 2 nodes are running
- ✓ TF tree is complete
- ✓ All topics are publishing
- ✓ Message rates are healthy

### TF Tree Verification

If RViz shows "message filter dropping message" errors, verify the TF tree:

```bash
# Quick TF check
./src/pb2025_rm_vision/adaptive_detector/scripts/verify_tf.sh

# Or manually check critical transform
ros2 run tf2_ros tf2_echo odom front_industrial_camera_optical_frame

# View complete TF tree
ros2 run tf2_tools view_frames
evince frames.pdf
```

**Expected TF Tree:**
```
odom
 └── base_link
     └── gimbal_yaw
         └── gimbal_pitch
             └── front_industrial_camera
                 └── front_industrial_camera_optical_frame
```

### Common Issues

#### Issue: RViz "message filter dropping message"
**Cause:** Missing TF transforms
**Solution:**
1. Ensure `use_robot_state_pub:=True` when launching
2. Verify TF topics: `ros2 topic list | grep tf`
3. Run diagnostic script

#### Issue: No camera image
**Cause:** Camera not publishing or not launched
**Solution:**
1. Check camera hardware connection
2. Verify `use_hik_camera:=True`
3. Test camera standalone: `ros2 topic echo /front_industrial_camera/image --once`

#### Issue: Detectors not publishing
**Cause:** Namespace or parameter issues
**Solution:**
1. Check detector nodes: `ros2 node list | grep detector`
2. Verify topics: `ros2 topic list | grep armors`
3. Expected topics:
   - `/opencv/detector/armors`
   - `/openvino/detector/armors`
   - `/detector/armors` (fusion output)

## Parameter Tuning

### Hot-Reload Parameters (No Restart Required!)

```bash
# Adjust brightness thresholds
ros2 param set /adaptive_detector brightness_low_threshold 60.0
ros2 param set /adaptive_detector brightness_high_threshold 180.0

# Adjust contrast threshold
ros2 param set /adaptive_detector std_threshold 25.0

# Enable verification mode (run both detectors)
ros2 param set /adaptive_detector enable_verification true

# Adjust hysteresis (stability)
ros2 param set /adaptive_detector hysteresis_count 5

# Enable debug logging
ros2 param set /adaptive_detector debug true
```

### Parameter File Configuration

Edit `src/pb2025_rm_vision/adaptive_detector/params/adaptive_detector.yaml`:

```yaml
adaptive_detector:
  ros__parameters:
    # Lighting thresholds
    brightness_low_threshold: 50.0    # Dark threshold
    brightness_high_threshold: 200.0  # Bright threshold
    std_threshold: 30.0               # Low contrast threshold

    # Verification mode
    enable_verification: false
    verification_confidence_threshold: 0.6

    # Hysteresis
    hysteresis_count: 3
    enable_hysteresis: true

    # Lighting evaluator
    downsample_ratio: 4    # 1/4 resolution for speed
    glare_threshold: 240   # 0-255

    # Debug
    debug: false
```

## Monitoring & Debugging

### View Current Mode and Lighting Metrics

```bash
# Enable debug mode
ros2 param set /adaptive_detector debug true

# Watch logs
ros2 run rqt_console rqt_console
```

**Debug Output Example:**
```
[Lighting] brightness_mean=85.23, brightness_std=42.15, glare_blobs=0, quality=0.782 | Current mode: 1
[Performance] Adaptive fusion took 523 us, armors: 2
```

### View All Parameters

```bash
ros2 param list /adaptive_detector
ros2 param describe /adaptive_detector brightness_low_threshold
```

### Topic Monitoring

```bash
# View input topics
ros2 topic echo /opencv/detector/armors
ros2 topic echo /openvino/detector/armors

# View fusion output
ros2 topic echo /detector/armors

# View camera image
ros2 run rqt_image_view rqt_image_view
```

## Performance

### Achieved Performance (Phase 2)

| Metric | Target | Status | Notes |
|--------|--------|--------|-------|
| Frame Rate | >70 Hz | ✅ **~100 Hz** | Async processing, no sync bottleneck |
| Latency | <15ms total | ✅ **~10ms** | OpenCV direct path, minimal overhead |
| Precision | No degradation | ✅ Achieved | Uses original detector output |
| OpenVINO Overhead | Minimal | ✅ **5-20 Hz** | Adaptive sampling based on lighting |
| Parameter Tuning | Hot-reload | ✅ Implemented | All parameters adjustable at runtime |

### Performance Comparison

| Mode | Frame Rate | OpenVINO Usage | Best For |
|------|------------|----------------|----------|
| OpenCV only | ~100 Hz | 0% | Normal lighting, maximum speed |
| OpenVINO only | ~40 Hz | 100% | Dark scenes, lower speed |
| **Adaptive (NORMAL)** | **~100 Hz** | **5-20%** | **All conditions, optimal balance** |
| Adaptive (OPENVINO_PRIMARY) | ~100 Hz | 50% | OpenCV struggling, fallback mode |
| Adaptive (TARGET_LOST) | ~100 Hz | 20% | Recovery mode |

## Development Phases

### ✅ Phase 1: MVP - Basic Switching (COMPLETED)

**Deliverables:**
- [x] Basic lighting evaluation (brightness, std, glare)
- [x] Simple threshold-based mode selection
- [x] Message synchronization for dual detectors
- [x] Parameter hot-reloading
- [x] Complete package structure and build system
- [x] Launch files for standalone and integrated use

### ✅ Phase 2: High-Performance Async System (COMPLETED)

**Deliverables:**
- [x] Asynchronous processing architecture (removed message synchronizer)
- [x] Adaptive frame skipping with lighting-based sampling rate
- [x] Three-state machine (NORMAL/OPENVINO_PRIMARY/TARGET_LOST)
- [x] Dynamic OpenVINO sampling (5-20 Hz based on brightness)
- [x] Target loss recovery mechanism
- [x] Real-time FPS display in debug image
- [x] Integration with main bringup system (`detector:=adaptive`)
- [x] Performance optimization: 40 Hz → ~100 Hz

**Performance Achieved:**
- Frame rate: ~100 Hz (2.5x improvement)
- OpenVINO overhead: 5-20% (adaptive)
- Latency: ~10ms total

### 📋 Phase 3: Advanced Features (Future)

**Planned:**
- [ ] Confidence-based weighted fusion
- [ ] Parameter preset system (indoor/outdoor/dark/bright)
- [ ] Advanced verification mode with cross-validation
- [ ] Machine learning-based mode selection
- [ ] Comprehensive performance benchmarking

## Tuning Guide

### Scenario-Based Tuning

**Indoor Arena (Bright, Uniform Lighting):**
```yaml
brightness_low_threshold: 80.0
brightness_high_threshold: 220.0
std_threshold: 35.0
hysteresis_count: 5
```

**Outdoor (Variable, High Contrast):**
```yaml
brightness_low_threshold: 40.0
brightness_high_threshold: 180.0
std_threshold: 25.0
enable_verification: true
hysteresis_count: 3
```

**Night Operation (Low Light):**
```yaml
brightness_low_threshold: 30.0
brightness_high_threshold: 150.0
std_threshold: 20.0
# Prefer OpenVINO in dark conditions
```

## Troubleshooting

### Issue: Mode switches too frequently

**Solution:** Increase hysteresis count
```bash
ros2 param set /adaptive_detector hysteresis_count 5
```

### Issue: Wrong detector selected for conditions

**Solution:** Adjust brightness/std thresholds based on your lighting
```bash
ros2 param set /adaptive_detector brightness_low_threshold 70.0
```

### Issue: High latency

**Solution:** Increase downsample ratio for faster evaluation
```bash
ros2 param set /adaptive_detector downsample_ratio 8
```

### Issue: Low frame rate in adaptive mode

**Solution:** The system now uses async processing and should achieve ~100 Hz. If frame rate is low:
```bash
# Check if both detectors are running
ros2 node list | grep detector

# Verify OpenCV is publishing at high rate
ros2 topic hz /opencv/detector/armors

# Check adaptive detector output rate
ros2 topic hz /detector/armors
```

Expected: `/detector/armors` should publish at ~100 Hz (OpenCV speed).

### Issue: OpenVINO not being used

**Check state:**
```bash
# Enable debug to see current state
ros2 param set /adaptive_detector debug true

# View debug image in RViz to see current mode
```

The top-right corner shows current mode (OPENCV/OPENVINO/RECOVERY) and FPS.

## API Reference

### Published Topics

| Topic | Type | Description |
|-------|------|-------------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | Fused detection output |

### Subscribed Topics

| Topic | Type | Description |
|-------|------|-------------|
| `/detector/image` | `sensor_msgs/msg/Image` | Camera image for lighting evaluation |
| `/opencv/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenCV detector output |
| `/openvino/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenVINO detector output |

### Parameters

See [Parameter Tuning](#parameter-tuning) section above.

## Contributing

This is an active development project. Current status: **Phase 1 MVP Complete**.

For Phase 2 development plans, see [Development Phases](#development-phases).

## License

MIT License - Copyright 2025 SMBU PolarBear Robotics Team

## References

- Original detector implementations: `armor_detector_opencv`, `armor_detector_openvino`
- Architecture design: Based on hybrid sequential fusion approach
- Performance targets: Intel NUC, 70+ Hz, <15ms latency
