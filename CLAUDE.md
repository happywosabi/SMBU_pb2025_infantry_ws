# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is the **pb2025_infantry_ws** ROS 2 workspace for the SMBU PolarBear Robotics Team's infantry robot for RoboMaster 2025. The workspace integrates serial communication with the robot's lower-level controller, vision processing for armor detection and tracking, and projectile motion calculations for auto-aiming.

**Key Components:**
- **Serial Communication**: `standard_robot_pp_ros2` - Driver for StandardRobot++ lower-level controller, handles serial protocol and publishes joint states for TF tree
- **Vision System**: `pb2025_rm_vision` - Modular vision pipeline with swappable detectors (OpenCV/OpenVINO), EKF-based tracking, and projectile motion compensation
- **Robot Description**: `pb2025_robot_description` - URDF/xacro robot model definitions using xmacro → SDF → URDF generation pipeline
- **Main Bringup**: `pb2025_infantry_bringup` - Top-level launch files and unified parameter configuration

**Architecture Pattern**: The system uses a composable node architecture (can run as single-process or multi-process) with centralized parameter management via `node_params.yaml`.

## Build System

This is a **ROS 2 Humble** workspace using **colcon** build system on **Ubuntu 22.04**.

### Initial Setup
```bash
# Clone workspace
git clone https://github.com/SMBU-PolarBear-Robotics-Team/pb2025_infantry_ws.git
cd pb2025_infantry_ws

# Import all dependencies using vcstool (defined in dependencies.repos)
vcs import --recursive . < dependencies.repos

# Install ROS dependencies
rosdep install -r --from-paths src --ignore-src --rosdistro $ROS_DISTRO -y
```

### Build Commands
```bash
# Standard build with symlink install (recommended for development)
colcon build --symlink-install --cmake-args -DCMAKE_BUILD_TYPE=Release --parallel-workers 10

# Build specific package
colcon build --packages-select <package_name> --symlink-install

# Build with debug symbols
colcon build --symlink-install --cmake-args -DCMAKE_BUILD_TYPE=Debug
```

**Important**: Always use `--symlink-install` flag - the workspace heavily uses Python launch files and YAML config files. Symlinks allow parameter changes to take effect without rebuilding.

### Special Dependencies
- **OpenVINO 2023.3**: Required for `armor_detector_openvino` detector option
- **git-lfs**: Required for large files (model files in vision packages)
- **Python packages**: `vcstool2`, `xmacro`
- **sdformat_tools**: For xmacro template processing in robot description

## Running the System

### Main Launch Command
```bash
# Full system launch (serial + vision + optional RViz)
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=opencv \
  use_rviz:=True
```

**Key Launch Arguments:**
- `detector:={opencv|openvino|adaptive}` - Choose vision detector backend
  - `opencv`: Traditional CV, ~100 Hz, best for normal lighting
  - `openvino`: Deep learning, ~40 Hz, best for dark/complex lighting
  - `adaptive`: **Recommended** - Async fusion, ~100 Hz with 5-20% OpenVINO overhead, adapts to lighting
- `use_rviz:={True|False}` - Enable RViz visualization
- `use_sim_time:={True|False}` - Use simulation clock (for rosbag playback)
- `use_composition:={True|False}` - Use composable nodes (single process) vs separate processes
- `params_file:=<path>` - Override default parameter file (default: `src/pb2025_infantry_bringup/params/node_params.yaml`)
- `use_robot_state_pub:={True|False}` - Manually publish robot state (used with rosbag playback)

### Module-Level Testing

**Camera Only:**
```bash
ros2 launch hik_camera_ros2_driver hik_camera_launch.py params_file:=<absolute_path_to_node_params.yaml>
```

**Serial Communication Only:**
```bash
ros2 launch standard_robot_pp_ros2 standard_robot_pp_ros2.launch.py \
  use_rviz:=True \
  params_file:=<absolute_path_to_node_params.yaml>
```

**Vision Pipeline Only:**
```bash
ros2 launch pb2025_vision_bringup rm_vision_reality_launch.py \
  use_composition:=True \
  use_rviz:=True \
  params_file:=<absolute_path_to_node_params.yaml>
```

**Note**: Parameter file paths must be **absolute paths** when passed to launch arguments.

## Rosbag Recording and Playback

### Automatic Recording (Preferred Method)
The system can automatically record rosbags triggered by referee system state:
1. Set `standard_robot_pp_ros2.record_rosbag: true` in `node_params.yaml`
2. Configure topics in `rosbag_recorder.topics` parameter
3. Recording starts at 5-second countdown, stops at match end

### Manual Recording
```bash
ros2 bag record -o infantry_$(date +%Y%m%d_%H%M%S) \
  /serial/gimbal_joint_state \
  /front_industrial_camera/image \
  /front_industrial_camera/camera_info \
  --compression-mode file --compression-format zstd -d 30
```

**Important**: Image topics consume significant storage. Consider reducing camera framerate in parameters or excluding image topics if not needed.

### Rosbag Playback
```bash
# Play with simulated time
ros2 bag play <rosbag_file>.bag --clock

# Then launch system with sim_time enabled
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  use_composition:=False \
  use_rviz:=True \
  use_sim_time:=True \
  use_hik_camera:=False \
  use_robot_state_pub:=True
```

**Note**: When using `--clock`, all launched nodes must set `use_sim_time:=True` to consume the simulated clock from `/clock` topic.

## Parameter Configuration

**Centralized Configuration**: All node parameters are defined in `src/pb2025_infantry_bringup/params/node_params.yaml`. This single file configures:
- Serial port settings (`standard_robot_pp_ros2`)
- Camera parameters (`hik_camera_ros2_driver`)
- Vision detector settings (`armor_detector_opencv`, `armor_detector_openvino`)
- Tracker parameters (`armor_tracker`)
- Projectile motion compensation (`projectile_motion`)

**Parameter Workflow**: Modify `node_params.yaml` → Re-launch (no rebuild needed due to `--symlink-install`)

**Important for Launch Files**: When working with launch files that use parameters, always use `nav2_common.launch.RewrittenYaml` to process parameter files. This ensures that ROS substitutions like `$(find-pkg-share package_name)` are properly expanded before being passed to nodes. Example:

```python
from launch_ros.descriptions import ParameterFile
from nav2_common.launch import RewrittenYaml

configured_params = ParameterFile(
    RewrittenYaml(
        source_file=params_file,
        root_key="",
        param_rewrites={"use_sim_time": use_sim_time},
        convert_types=True,
    ),
    allow_substs=True,
)

# Then use: parameters=[configured_params]
```

**Do NOT** pass raw parameter files directly to nodes, as substitutions will not be expanded.

## Serial Communication Protocol

The `standard_robot_pp_ros2` package implements a custom serial protocol for communication with the StandardRobot++ lower-level controller:

**Frame Structure:**
- Frame header (4 bytes): SOF (0x5A) + length + packet ID + CRC8
- Timestamp (4 bytes): Lower controller runtime
- Data segment (variable): Packet-specific content
- Checksum (2 bytes): Frame integrity verification

**Published Topics:**
- `/serial/gimbal_joint_state` - Dynamic gimbal joint positions (yaw/pitch) at 200 Hz
- Referee system data packets (various topics)

**TF Tree Generation**: Joint states → `joint_state_publisher` → `robot_state_publisher` → Full static + dynamic TF tree

**udev Configuration**: Run `./script/create_udev_rules.sh` once per machine to set up serial port permissions for RoboMaster C-Type development board.

## Vision Pipeline Architecture

The vision system follows a modular pipeline design with message passing:

**Pipeline Flow:**
```
hik_camera_ros2_driver
  ├─ /front_industrial_camera/image
  ├─ /front_industrial_camera/camera_info
  │
  ├─► armor_detector_{opencv|openvino}
  │   └─ /detector/armors (auto_aim_interfaces::msg::Armors)
  │
  ├─► armor_tracker
  │   ├─ Subscribes: /detector/armors + /serial/gimbal_joint_state
  │   ├─ EKF tracking in gimbal_pitch_odom frame
  │   └─ /tracker/target (auto_aim_interfaces::msg::Target)
  │
  └─► projectile_motion
      ├─ Subscribes: /tracker/target + TF tree
      ├─ Ballistic compensation (gravity, projectile speed)
      └─ /cmd_gimbal (gimbal control commands)
```

**Detector Backends:**
- `opencv`: Traditional CV approach (lights → contours → armor classification)
- `openvino`: Deep learning ONNX model inference (requires OpenVINO 2023.3)

**Tracker Details:**
- Extended Kalman Filter for 3D position + orientation state estimation
- Handles armor switching on rotating turrets
- Target frame: `gimbal_pitch_odom` (accounts for robot motion)

**Key Vision Parameters:**
- `detect_color`: 0=red, 1=blue (can be set automatically by serial communication via `set_detector_color` parameter)
- Detector thresholds in `node_params.yaml` under respective detector namespace
- EKF covariances in `armor_tracker` parameters

## Adaptive Detector (High-Performance Async Fusion)

The `adaptive_detector` package provides high-performance fusion of OpenCV and OpenVINO detectors using **asynchronous processing and adaptive frame skipping** for optimal performance across all lighting conditions.

### Quick Start

```bash
# Recommended: Launch via main bringup (integrated with full system)
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True

# Alternative: Standalone launch
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

### Architecture (Phase 2 - Async System)

```
Camera (100 Hz)
  ├─> OpenCV Detector (every frame) ──> Immediate publish
  ├─> OpenVINO Detector (frame skipping) ──> Cached result
  └─> Lighting Evaluator ──> Dynamic sampling rate

Adaptive Fusion (Async callbacks)
  ├─ State Machine: NORMAL / OPENVINO_PRIMARY / TARGET_LOST
  └─> /detector/armors (100 Hz output)
```

**Key Improvements (Phase 2):**
- **Asynchronous processing**: Removed message synchronizer bottleneck
- **Adaptive frame skipping**: OpenVINO sampling rate adjusts based on lighting
  - Bright (>150): 5 Hz (every 20 frames)
  - Medium (80-150): 10 Hz (every 10 frames)
  - Dark (<80): 20 Hz (every 5 frames)
- **Three-state machine**:
  - NORMAL: OpenCV primary, OpenVINO background monitoring
  - OPENVINO_PRIMARY: OpenCV missing 3x, switch to OpenVINO (50 Hz)
  - TARGET_LOST: Recovery mode, OpenVINO 20 Hz search
- **Performance**: 40 Hz → **~100 Hz** (2.5x improvement)

### Performance Metrics

| Metric | Phase 1 (Sync) | Phase 2 (Async) | Improvement |
|--------|----------------|-----------------|-------------|
| Frame Rate | ~40 Hz | **~100 Hz** | 2.5x |
| OpenVINO Overhead | 100% | **5-20%** | Adaptive |
| Latency | ~25ms | **~10ms** | 2.5x faster |

### Hot-Reloadable Parameters

```bash
# Adjust brightness thresholds (affects sampling rate)
ros2 param set /adaptive_detector brightness_low_threshold 50.0
ros2 param set /adaptive_detector brightness_high_threshold 200.0

# Enable debug to see FPS and current mode in RViz
ros2 param set /adaptive_detector debug true
```

### Debug Visualization

When `debug: true`, the `/adaptive_detector/debug_img` topic shows:
- **Top-right corner**: `XX.X FPS | OPENCV/OPENVINO/RECOVERY` (color-coded)
- **Left side**: Current mode, brightness, OpenVINO sampling rate, armor count

### Documentation

See `src/pb2025_rm_vision/adaptive_detector/README.md` for full documentation.

### Development Status

- ✅ Phase 1: Basic lighting evaluation and threshold-based switching - **COMPLETED**
- ✅ Phase 2: High-performance async system with adaptive sampling - **COMPLETED**
- 📋 Phase 3: Advanced features (confidence fusion, ML-based selection) - Planned

## Architecture Patterns

### Composable Node System

All major nodes are registered as composable nodes via `rclcpp_components_register_node()`. This enables:

**Single-Process Mode** (`use_composition:=True`):
- All nodes run in one process container
- Zero-copy message passing with `use_intra_process_comms: True`
- Lower CPU overhead, optimal for production

**Multi-Process Mode** (`use_composition:=False`):
- Each node runs as separate process
- Easier debugging with individual node logs
- Optional auto-restart with `use_respawn:=True`

### Launch File Hierarchy

The workspace uses a hierarchical launch structure:

```
bringup.launch.py (top level)
├─ standard_robot_pp_ros2.launch.py (serial driver)
├─ rm_vision_reality_launch.py (vision pipeline)
│  ├─ vision_launch.py (core vision nodes)
│  │  ├─ Dynamic detector selection based on 'detector' argument
│  │  └─ Nodes: camera, detector, tracker, projectile_motion
│  └─ robot_description_launch.py (URDF + TF tree)
└─ rviz_launch.py (visualization)
```

When creating new launch files:
- Use `RewrittenYaml` for parameter processing (see Parameter Configuration section)
- Pass `use_sim_time` through param_rewrites
- Support both composable and non-composable execution patterns

### Message Interface Organization

Custom messages are defined in `src/interfaces/`:

**auto_aim_interfaces** (vision-specific):
- `Armor.msg`: Single detected armor (pose, number, distance)
- `Armors.msg`: Collection of detected armors
- `Target.msg`: Tracked target with velocity, position, yaw

**pb_rm_interfaces** (robot control):
- `Gimbal.msg`, `GimbalCmd.msg`: Gimbal state and commands
- `RobotStateInfo.msg`: Robot state from lower controller
- Referee system messages (GameStatus, RobotStatus, etc.)

## Coordinate Frames

**Key Frames:**
- `odom` - Fixed world frame (match start position)
- `base_link` - Robot chassis center
- `gimbal_yaw` - Gimbal yaw axis
- `gimbal_pitch` - Gimbal pitch axis
- `gimbal_pitch_odom` - Pitch axis in odometry frame (used for tracking)
- `front_industrial_camera_optical_frame` - Camera optical frame

**TF Sources:**
- Static transforms: `robot_state_publisher` from URDF
- Dynamic transforms: `joint_state_publisher` from serial gimbal joints (200 Hz)

**URDF Generation**: The robot description uses xmacro templates processed through:
```
xmacro template → XMLMacro4sdf → SDF → UrdfGenerator → URDF → robot_state_publisher
```

## Development Patterns

### Composable Nodes
Most nodes support composition (run in single process for efficiency) via `use_composition:=True`. For debugging, use `use_composition:=False` with `use_respawn:=True` to restart crashed nodes.

### Debug Mode
Many nodes have `debug: true` parameter to enable visualization markers and detailed logging.

### Camera Settings
Adjust `acquisition_frame_rate`, `exposure_time`, `gain` in `node_params.yaml` for different lighting conditions. Reduce framerate for lower rosbag size.

### Dependencies Management
All external dependencies are tracked in `dependencies.repos`. Update all submodules with `vcs pull ./src`.

### Parameter Namespace Convention
Parameters in `node_params.yaml` are organized by node name:
```yaml
node_name:
  ros__parameters:
    parameter_name: value
```

This matches the node's declared namespace for automatic parameter loading.

## Known Issues and Workarounds

### RViz Launch in adaptive_fusion_launch.py

The `adaptive_fusion_launch.py` currently has RViz enabled by default (condition removed due to evaluation issues). If you don't need RViz, simply close the window - other nodes will continue running.

**Context**: There was an issue with `condition=IfCondition(use_rviz)` not working correctly in certain launch contexts. This is documented in `src/pb2025_rm_vision/adaptive_detector/RVIZ_LAUNCH_RESOLVED.md`.

### OpenVINO Model Path Expansion

Always use `RewrittenYaml` when launching nodes that use `$(find-pkg-share)` substitutions in parameters. Direct parameter file passing will not expand these macros, causing "model_path empty" errors.

See `src/pb2025_rm_vision/adaptive_detector/MACRO_EXPANSION_FIX_COMPLETE.md` for complete details.

### WSL/WSLg Display Issues

On WSL systems, RViz may start but not display a window. This is an X11/WSLg configuration issue, not a code issue. Verify with:
```bash
xeyes &  # Test if GUI apps work
```

If GUI doesn't work, restart WSL (`wsl --shutdown` in PowerShell) or configure X11 server (VcXsrv/Xming on Windows 10).

## Testing

Run unit tests for specific packages:
```bash
# Build with tests
colcon build --packages-select <package_name> --cmake-args -DCMAKE_BUILD_TYPE=Debug

# Run tests
colcon test --packages-select <package_name>
colcon test-result --verbose
```

Test files are located in `<package>/test/` directories where available (e.g., `armor_detector_opencv/test/`).

## Critical File Locations

**Configuration:**
- Main parameters: `src/pb2025_infantry_bringup/params/node_params.yaml`
- Camera calibration: `src/pb2025_infantry_bringup/params/camera_info.yaml`
- Dependencies: `dependencies.repos` (root)

**Launch Entry Points:**
- Full system: `src/pb2025_infantry_bringup/launch/bringup.launch.py`
- Serial only: `src/standard_robot_pp_ros2/launch/standard_robot_pp_ros2.launch.py`
- Vision only: `src/pb2025_rm_vision/pb2025_vision_bringup/launch/rm_vision_reality_launch.py`
- Adaptive fusion: `src/pb2025_rm_vision/adaptive_detector/launch/adaptive_fusion_launch.py`

**Core Implementation:**
- Serial protocol: `src/standard_robot_pp_ros2/include/standard_robot_pp_ros2/packet_typedef.hpp`
- Serial driver: `src/standard_robot_pp_ros2/src/standard_robot_pp_ros2.cpp`
- OpenCV detector: `src/pb2025_rm_vision/armor_detector_opencv/src/detector_node.cpp`
- Tracker (EKF): `src/pb2025_rm_vision/armor_tracker/src/tracker_node.cpp`
