# Adaptive Detector - 光照自适应融合检测系统

## 概述

`adaptive_detector` 软件包实现了一个高性能的自适应融合检测系统，智能地结合了 OpenCV（传统计算机视觉）和 OpenVINO（基于 YOLO 的深度学习）装甲板检测器，通过**异步处理和帧跳跃**在不同光照条件下实现最优性能。

**核心特性：**
- ✅ **高速异步处理** - ~100 FPS（OpenCV 速度），无同步瓶颈
- ✅ **自适应帧跳跃** - OpenVINO 采样率根据光照自动调整（5-20 Hz）
- ✅ **智能状态机** - 基于检测成功率自动切换模式
- ✅ **光照驱动优化** - 暗光/中等/明亮条件下的动态采样率
- ✅ **目标丢失恢复** - 目标丢失时自动恢复模式
- ✅ **热重载参数** - 无需重启即可调整阈值
- ✅ **实时 FPS 显示** - RViz 调试图像中的可视化反馈

## 系统架构

### 异步处理流程

```mermaid
graph TB
    Camera[相机图像 100 Hz] --> OpenCV[OpenCV 检测器<br/>每帧处理 ~100 Hz]
    Camera --> OpenVINO[OpenVINO 检测器<br/>基于状态的帧跳跃]
    Camera --> Lighting[光照评估器<br/>~0.5ms]

    OpenCV --> OpenCVPub[立即发布到融合节点]
    OpenVINO --> OpenVINOCache[缓存结果供融合使用]
    Lighting --> SamplingRate[动态采样率计算]

    OpenCVPub --> Fusion[自适应融合节点<br/>异步回调]
    OpenVINOCache --> Fusion
    SamplingRate --> OpenVINO

    Fusion --> StateMachine[状态机：选择最佳结果]
    StateMachine --> Output[/detector/armors<br/>100 Hz 输出]
    Output --> Tracker[跟踪器]

    style Camera fill:#e1f5ff
    style OpenCV fill:#c8e6c9
    style OpenVINO fill:#fff9c4
    style Fusion fill:#ffccbc
    style Output fill:#f8bbd0
    style Tracker fill:#d1c4e9
```

### 系统运行流程

```mermaid
sequenceDiagram
    participant C as 相机
    participant L as 光照评估
    participant OCV as OpenCV检测器
    participant OVI as OpenVINO检测器
    participant F as 融合节点
    participant T as 跟踪器

    Note over C,T: 初始化：NORMAL 状态

    loop 每帧 (10ms)
        C->>OCV: 图像帧
        C->>L: 图像帧
        OCV->>F: 装甲板检测结果

        alt OpenCV 检测成功
            F->>F: 更新状态：NORMAL
            F->>T: 发布 OpenCV 结果
        else OpenCV 连续失败 3 次
            F->>F: 切换状态：OPENVINO_PRIMARY
            Note over F: OpenVINO 采样率提升至 50 Hz
        end

        L->>L: 计算亮度均值

        alt 亮度 > 150 (明亮)
            L->>OVI: 每 20 帧采样 (5 Hz)
        else 亮度 80-150 (中等)
            L->>OVI: 每 10 帧采样 (10 Hz)
        else 亮度 < 80 (暗光)
            L->>OVI: 每 5 帧采样 (20 Hz)
        end

        alt 到达采样帧
            C->>OVI: 图像帧
            OVI->>F: 装甲板检测结果（缓存）
        end

        alt 目标丢失 > 5 秒
            F->>F: 切换状态：TARGET_LOST
            Note over F: OpenVINO 采样率固定 20 Hz<br/>优先使用 OpenVINO 结果
        end
    end
```

### 系统状态

| 状态 | 触发条件 | OpenCV 频率 | OpenVINO 频率 | 输出优先级 |
|------|---------|-------------|---------------|-----------|
| **NORMAL** | 默认，OpenCV 正常检测 | 每帧 (100 Hz) | 5-20 Hz（基于光照） | OpenCV |
| **OPENVINO_PRIMARY** | OpenCV 连续失败 3 次，OpenVINO 检测成功 | 每帧 (100 Hz) | 每 2 帧 (50 Hz) | OpenVINO |
| **TARGET_LOST** | 超过 5 秒无检测 | 每帧 (100 Hz) | 每 5 帧 (20 Hz) | OpenVINO 优先 |

### 基于光照的采样率

| 亮度值 | 条件 | OpenVINO 采样 | 原因 |
|--------|------|--------------|------|
| > 150 | 正常光照 | 每 20 帧 (5 Hz) | OpenCV 足够，最小开销 |
| 80-150 | 中等光照 | 每 10 帧 (10 Hz) | 适度监控 |
| < 80 | 暗光 | 每 5 帧 (20 Hz) | OpenVINO 优势，高采样率 |

## 安装与编译

```bash
# 导航到工作空间
cd ~/pb2025_infantry_ws

# 编译软件包
colcon build --packages-select adaptive_detector --symlink-install

# 加载工作空间
source install/setup.bash
```

## 使用方法

### 推荐：通过主启动文件启动（集成模式）

```bash
# 启动完整系统（包含自适应融合）
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True
```

此命令启动完整系统，包括串口通信、视觉和跟踪器。

### 备选：独立启动自适应融合系统

```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

**启动参数：**
- `params_file`: 主参数文件 node_params.yaml 的路径（默认：来自 pb2025_infantry_bringup）
- `adaptive_params_file`: adaptive_detector.yaml 的路径（默认：来自 adaptive_detector）
- `use_sim_time`: 使用仿真时钟（默认：false）
- `use_hik_camera`: 启动相机驱动（默认：True）
- `use_respawn`: 自动重启崩溃的节点（默认：False）
- `use_rviz`: 启动 RViz 可视化（默认：False）
- `rviz_config_file`: RViz 配置文件路径（默认：vision_default_view.rviz）
- `use_robot_state_pub`: 启动 robot_state_publisher 以提供 TF 树（默认：True）
- `robot_name`: 机器人 URDF 模型名称（默认：pb2025_infantry_robot）
- `log_level`: ROS 日志级别（默认：info）

**重要提示：** 启动文件包含 `robot_state_publisher` 和 `joint_state_publisher` 以提供 RViz 可视化所需的 TF 树。如果看到 RViz 消息过滤器错误，请确保 `use_robot_state_pub:=True`（默认值）。

### 示例：使用自定义参数启动

```bash
# 启用 RViz
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_rviz:=True

# 不启动相机，启用 RViz 和调试日志
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_rviz:=True \
  log_level:=debug

# 用于 rosbag 回放，启用 RViz
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_sim_time:=True \
  use_rviz:=True
```

### 独立自适应检测器节点

如果两个检测器已经在运行，只需启动融合节点：

```bash
ros2 launch adaptive_detector adaptive_detector_launch.py
```

## 系统诊断

### 快速健康检查

运行诊断脚本以验证所有组件正常工作：

```bash
./src/pb2025_rm_vision/adaptive_detector/scripts/diagnose_system.sh
```

检查项目：
- ✓ 所有 ROS 2 节点正在运行
- ✓ TF 树完整
- ✓ 所有话题正在发布
- ✓ 消息频率正常

### TF 树验证

如果 RViz 显示"message filter dropping message"错误，验证 TF 树：

```bash
# 快速 TF 检查
./src/pb2025_rm_vision/adaptive_detector/scripts/verify_tf.sh

# 或手动检查关键变换
ros2 run tf2_ros tf2_echo odom front_industrial_camera_optical_frame

# 查看完整 TF 树
ros2 run tf2_tools view_frames
evince frames.pdf
```

**预期的 TF 树：**
```
odom
 └── base_link
     └── gimbal_yaw
         └── gimbal_pitch
             └── front_industrial_camera
                 └── front_industrial_camera_optical_frame
```

### 常见问题

#### 问题：RViz "message filter dropping message"
**原因：** 缺少 TF 变换
**解决方案：**
1. 确保启动时 `use_robot_state_pub:=True`
2. 验证 TF 话题：`ros2 topic list | grep tf`
3. 运行诊断脚本

#### 问题：无相机图像
**原因：** 相机未发布或未启动
**解决方案：**
1. 检查相机硬件连接
2. 验证 `use_hik_camera:=True`
3. 单独测试相机：`ros2 topic echo /front_industrial_camera/image --once`

#### 问题：检测器未发布
**原因：** 命名空间或参数问题
**解决方案：**
1. 检查检测器节点：`ros2 node list | grep detector`
2. 验证话题：`ros2 topic list | grep armors`
3. 预期话题：
   - `/opencv/detector/armors`
   - `/openvino/detector/armors`
   - `/detector/armors`（融合输出）

## 参数调优

### 热重载参数（无需重启！）

```bash
# 调整亮度阈值
ros2 param set /adaptive_detector brightness_low_threshold 60.0
ros2 param set /adaptive_detector brightness_high_threshold 180.0

# 调整对比度阈值
ros2 param set /adaptive_detector std_threshold 25.0

# 启用验证模式（运行两个检测器）
ros2 param set /adaptive_detector enable_verification true

# 调整滞后（稳定性）
ros2 param set /adaptive_detector hysteresis_count 5

# 启用调试日志
ros2 param set /adaptive_detector debug true
```

### 参数文件配置

编辑 `src/pb2025_rm_vision/adaptive_detector/params/adaptive_detector.yaml`：

```yaml
adaptive_detector:
  ros__parameters:
    # 光照阈值
    brightness_low_threshold: 50.0    # 暗光阈值
    brightness_high_threshold: 200.0  # 明亮阈值
    std_threshold: 30.0               # 低对比度阈值

    # 验证模式
    enable_verification: false
    verification_confidence_threshold: 0.6

    # 滞后
    hysteresis_count: 3
    enable_hysteresis: true

    # 光照评估器
    downsample_ratio: 4    # 1/4 分辨率以提高速度
    glare_threshold: 240   # 0-255

    # 调试
    debug: false
```

## 监控与调试

### 查看当前模式和光照指标

```bash
# 启用调试模式
ros2 param set /adaptive_detector debug true

# 观察日志
ros2 run rqt_console rqt_console
```

**调试输出示例：**
```
[Lighting] brightness_mean=85.23, brightness_std=42.15, glare_blobs=0, quality=0.782 | Current mode: 1
[Performance] Adaptive fusion took 523 us, armors: 2
```

### 查看所有参数

```bash
ros2 param list /adaptive_detector
ros2 param describe /adaptive_detector brightness_low_threshold
```

### 话题监控

```bash
# 查看输入话题
ros2 topic echo /opencv/detector/armors
ros2 topic echo /openvino/detector/armors

# 查看融合输出
ros2 topic echo /detector/armors

# 查看相机图像
ros2 run rqt_image_view rqt_image_view
```

## 性能

### 已实现性能（第二阶段）

| 指标 | 目标 | 状态 | 备注 |
|------|------|------|------|
| 帧率 | >70 Hz | ✅ **~100 Hz** | 异步处理，无同步瓶颈 |
| 延迟 | <15ms 总计 | ✅ **~10ms** | OpenCV 直接路径，最小开销 |
| 精度 | 无降级 | ✅ 已实现 | 使用原始检测器输出 |
| OpenVINO 开销 | 最小 | ✅ **5-20 Hz** | 基于光照的自适应采样 |
| 参数调优 | 热重载 | ✅ 已实现 | 所有参数可在运行时调整 |

### 性能对比

| 模式 | 帧率 | OpenVINO 使用率 | 最适场景 |
|------|------|----------------|---------|
| 仅 OpenCV | ~100 Hz | 0% | 正常光照，最大速度 |
| 仅 OpenVINO | ~40 Hz | 100% | 暗光场景，较低速度 |
| **自适应 (NORMAL)** | **~100 Hz** | **5-20%** | **所有条件，最优平衡** |
| 自适应 (OPENVINO_PRIMARY) | ~100 Hz | 50% | OpenCV 困难，回退模式 |
| 自适应 (TARGET_LOST) | ~100 Hz | 20% | 恢复模式 |

## 开发阶段

### ✅ 第一阶段：MVP - 基础切换（已完成）

**交付内容：**
- [x] 基础光照评估（亮度、标准差、眩光）
- [x] 简单的基于阈值的模式选择
- [x] 双检测器消息同步
- [x] 参数热重载
- [x] 完整的软件包结构和构建系统
- [x] 独立和集成使用的启动文件

### ✅ 第二阶段：高性能异步系统（已完成）

**交付内容：**
- [x] 异步处理架构（移除消息同步器）
- [x] 基于光照的自适应帧跳跃和采样率
- [x] 三状态机（NORMAL/OPENVINO_PRIMARY/TARGET_LOST）
- [x] 动态 OpenVINO 采样（基于亮度的 5-20 Hz）
- [x] 目标丢失恢复机制
- [x] 调试图像中的实时 FPS 显示
- [x] 与主启动系统集成（`detector:=adaptive`）
- [x] 性能优化：40 Hz → ~100 Hz

**已实现性能：**
- 帧率：~100 Hz（2.5 倍提升）
- OpenVINO 开销：5-20%（自适应）
- 延迟：~10ms 总计

### 📋 第三阶段：高级功能（未来）

**计划：**
- [ ] 基于置信度的加权融合
- [ ] 参数预设系统（室内/室外/暗光/明亮）
- [ ] 高级验证模式与交叉验证
- [ ] 基于机器学习的模式选择
- [ ] 全面的性能基准测试

## 调优指南

### 基于场景的调优

**室内场地（明亮、均匀光照）：**
```yaml
brightness_low_threshold: 80.0
brightness_high_threshold: 220.0
std_threshold: 35.0
hysteresis_count: 5
```

**室外（多变、高对比度）：**
```yaml
brightness_low_threshold: 40.0
brightness_high_threshold: 180.0
std_threshold: 25.0
enable_verification: true
hysteresis_count: 3
```

**夜间作业（低光照）：**
```yaml
brightness_low_threshold: 30.0
brightness_high_threshold: 150.0
std_threshold: 20.0
# 在暗光条件下优先使用 OpenVINO
```

## 故障排除

### 问题：模式切换过于频繁

**解决方案：** 增加滞后计数
```bash
ros2 param set /adaptive_detector hysteresis_count 5
```

### 问题：为当前条件选择了错误的检测器

**解决方案：** 根据光照调整亮度/标准差阈值
```bash
ros2 param set /adaptive_detector brightness_low_threshold 70.0
```

### 问题：高延迟

**解决方案：** 增加下采样比率以加快评估
```bash
ros2 param set /adaptive_detector downsample_ratio 8
```

### 问题：自适应模式下帧率低

**解决方案：** 系统现在使用异步处理，应达到 ~100 Hz。如果帧率低：
```bash
# 检查两个检测器是否都在运行
ros2 node list | grep detector

# 验证 OpenCV 是否以高频率发布
ros2 topic hz /opencv/detector/armors

# 检查自适应检测器输出频率
ros2 topic hz /detector/armors
```

预期：`/detector/armors` 应以 ~100 Hz 发布（OpenCV 速度）。

### 问题：未使用 OpenVINO

**检查状态：**
```bash
# 启用调试以查看当前状态
ros2 param set /adaptive_detector debug true

# 在 RViz 中查看调试图像以查看当前模式
```

右上角显示当前模式（OPENCV/OPENVINO/RECOVERY）和 FPS。

## API 参考

### 发布话题

| 话题 | 类型 | 描述 |
|------|------|------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | 融合检测输出 |

### 订阅话题

| 话题 | 类型 | 描述 |
|------|------|------|
| `/detector/image` | `sensor_msgs/msg/Image` | 用于光照评估的相机图像 |
| `/opencv/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenCV 检测器输出 |
| `/openvino/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenVINO 检测器输出 |

### 参数

参见上方[参数调优](#参数调优)部分。

## 贡献

这是一个活跃的开发项目。当前状态：**第二阶段已完成**。

关于第三阶段开发计划，请参见[开发阶段](#开发阶段)。

## 许可证

MIT License - Copyright 2025 SMBU PolarBear Robotics Team

## 参考

- 原始检测器实现：`armor_detector_opencv`、`armor_detector_openvino`
- 架构设计：基于混合顺序融合方法
- 性能目标：Intel NUC，70+ Hz，<15ms 延迟
