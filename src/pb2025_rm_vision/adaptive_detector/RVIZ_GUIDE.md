# Adaptive Detector - RViz Debugging Guide

## Quick Launch Commands

### Basic Launch (No RViz)
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

### Launch with RViz
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True
```

### Full Debug Mode (RViz + Debug Logging)
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_rviz:=True \
  log_level:=debug
```

## RViz Configuration

The default RViz configuration (`vision_default_view.rviz`) includes:
- Camera image display
- Detected armor markers
- Robot TF tree
- Tracker state visualization

### Custom RViz Config

To use your own RViz configuration:
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_rviz:=True \
  rviz_config_file:=/path/to/your/config.rviz
```

## What You'll See in RViz

1. **Camera View**: Raw image from `/front_industrial_camera/image`
2. **Detector Outputs**:
   - OpenCV detections: `/opencv/detector/armors`
   - OpenVINO detections: `/openvino/detector/armors`
   - Fusion output: `/detector/armors` (selected result)
3. **Tracker**: Target position and velocity in 3D
4. **TF Tree**: Robot joints and coordinate frames

## Debugging Workflow

### Step 1: Launch with RViz
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True
```

### Step 2: Enable Debug Mode
In another terminal:
```bash
ros2 param set /adaptive_detector debug true
```

### Step 3: Monitor Lighting Metrics
Watch the terminal output for lighting evaluation:
```
[Lighting] brightness_mean=120.45, brightness_std=35.22, glare_blobs=0, quality=0.856 | Current mode: 0
```

### Step 4: Adjust Thresholds in Real-Time
```bash
# If switching too much to OpenVINO (mode 1)
ros2 param set /adaptive_detector brightness_low_threshold 40.0

# If switching too much to OpenCV (mode 0)
ros2 param set /adaptive_detector brightness_high_threshold 220.0
```

### Step 5: Compare Detectors
In RViz, add displays for:
- `/opencv/detector/armors` (MarkerArray)
- `/openvino/detector/armors` (MarkerArray)
- `/detector/armors` (MarkerArray) - fusion output

This allows you to visually compare which detector is being selected.

## Rosbag Playback with RViz

For testing with recorded data:
```bash
# Terminal 1: Play rosbag
ros2 bag play your_rosbag.bag --clock

# Terminal 2: Launch with sim time and RViz
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_sim_time:=True \
  use_rviz:=True
```

## Performance Monitoring

While RViz is running, monitor performance:
```bash
# Check frame rates
ros2 topic hz /detector/armors

# Check latency (enable debug mode first)
# Watch terminal output for:
[Performance] Adaptive fusion took 523 us, armors: 2
```

## Tips

1. **Reduce CPU usage**: Close RViz when not debugging
2. **Better visualization**: Adjust marker size in RViz display settings
3. **Compare modes**: Use verification mode to see both detectors:
   ```bash
   ros2 param set /adaptive_detector enable_verification true
   ```

## Troubleshooting

### RViz doesn't show detections
- Check if topics are publishing: `ros2 topic list`
- Verify frame IDs match in RViz Fixed Frame setting
- Ensure detectors are receiving images: `ros2 topic hz /front_industrial_camera/image`

### RViz freezes or lags
- Reduce camera resolution in `node_params.yaml`
- Disable image display in RViz
- Close other resource-intensive applications

### Wrong Fixed Frame
Set Fixed Frame in RViz to: `odom` or `base_link`
