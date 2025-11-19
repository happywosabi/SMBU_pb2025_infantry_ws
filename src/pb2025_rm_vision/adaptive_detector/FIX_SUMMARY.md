# RViz显示问题修复总结

## 问题描述
RViz无法显示画面，出现错误：
```
[rviz2] Message Filter dropping message: frame 'front_industrial_camera_optical_frame'
at time ... for reason 'discarding message because the queue is full'
```

## 根本原因
**缺少TF变换树** - adaptive_fusion_launch.py没有启动robot_state_publisher和joint_state_publisher，导致RViz无法将相机坐标系转换到固定坐标系（odom）。

## 修复内容

### 1. 添加了robot_state_publisher
- 从URDF发布静态TF变换（odom→base_link→gimbal等）
- 新增launch参数：`use_robot_state_pub`（默认：True）
- 新增launch参数：`robot_name`（默认：pb2025_infantry_robot）

### 2. 添加了joint_state_publisher
- 聚合动态关节状态（云台yaw/pitch）
- 将`/serial/gimbal_joint_state`转换为TF变换

### 3. 调整了节点启动顺序
```
1. robot_state_publisher (FIRST - 发布TF树)
2. joint_state_publisher (SECOND - 更新动态关节)
3. camera_node
4. detectors
5. adaptive_detector
6. tracker
7. projectile_motion
8. rviz (LAST)
```

## 使用方法

### 基础启动
```bash
# 完整系统（包含TF树）
ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True

# 如果不需要robot_state_publisher（例如已经有serial driver在运行）
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_robot_state_pub:=False \
  use_rviz:=True
```

### 诊断系统
```bash
# 快速健康检查
./src/pb2025_rm_vision/adaptive_detector/scripts/diagnose_system.sh

# TF树验证
./src/pb2025_rm_vision/adaptive_detector/scripts/verify_tf.sh

# 手动检查TF
ros2 run tf2_ros tf2_echo odom front_industrial_camera_optical_frame
```

### 预期结果
修复后应该看到：
- ✅ RViz正常显示相机画面
- ✅ 无"message filter dropping"错误
- ✅ TF树完整：`ros2 topic list | grep tf` 显示 `/tf` 和 `/tf_static`
- ✅ 所有检测器正常发布到对应话题

## 新增launch参数

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `use_robot_state_pub` | True | 启动robot_state_publisher |
| `robot_name` | pb2025_infantry_robot | URDF模型名称 |
| `use_rviz` | False | 启动RViz |
| `use_hik_camera` | True | 启动相机驱动 |

## 故障排查

### 问题1: TF变换仍然缺失
**检查**:
```bash
ros2 node list | grep robot_state_publisher
ros2 topic list | grep tf
```
**解决**: 确保 `use_robot_state_pub:=True` (默认值)

### 问题2: 相机图像不显示
**检查**:
```bash
ros2 topic echo /front_industrial_camera/image --once
```
**解决**: 检查相机硬件连接或使用 `use_hik_camera:=False` 用rosbag测试

### 问题3: 检测器话题不存在
**检查**:
```bash
ros2 topic list | grep armors
# 应该显示:
# /opencv/detector/armors
# /openvino/detector/armors
# /detector/armors
```
**解决**: 检查检测器节点是否运行 `ros2 node list | grep detector`

## 重要提示

1. **TF树依赖**: 系统需要完整的TF树才能在RViz中显示。robot_state_publisher是必需的。

2. **节点启动顺序**: robot_state_publisher必须在所有其他节点之前启动，否则可能出现TF查找失败。

3. **相机硬件**: 如果没有相机硬件，使用 `use_hik_camera:=False` 并通过rosbag提供图像数据。

4. **Serial Driver**: joint_state_publisher需要 `/serial/gimbal_joint_state` 话题。如果没有serial driver运行，静态TF仍然有效，但云台运动不会反映在TF树中。

## 验证步骤

```bash
# 1. Source环境
source ~/pb2025_infantry_ws/install/setup.bash

# 2. 启动系统
ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True

# 3. 在新终端运行诊断（等待所有节点启动后）
source ~/pb2025_infantry_ws/install/setup.bash
./src/pb2025_rm_vision/adaptive_detector/scripts/diagnose_system.sh

# 4. 检查RViz是否正常显示
```

## 修改的文件

1. `src/pb2025_rm_vision/adaptive_detector/launch/adaptive_fusion_launch.py`
   - 添加robot_state_publisher和joint_state_publisher
   - 新增launch参数
   - 调整节点启动顺序

2. `src/pb2025_rm_vision/adaptive_detector/README.md`
   - 添加System Diagnostics章节
   - 更新launch参数说明
   - 添加常见问题解决方案

3. `src/pb2025_rm_vision/adaptive_detector/scripts/`
   - `diagnose_system.sh` - 完整系统诊断脚本
   - `verify_tf.sh` - TF树快速验证脚本

4. `CLAUDE.md`
   - 更新adaptive_detector快速入门说明

## 下次启动

现在可以直接使用：
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True
```

所有TF和话题问题已解决！
