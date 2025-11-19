# PB2025步兵机器人视觉系统开发手册

> **面向新手的详细指南**
> SMBU PolarBear Robotics Team
> 更新日期：2025-11-17

---

## 目录

1. [项目简介](#1-项目简介)
2. [系统架构](#2-系统架构)
3. [ROS节点详解](#3-ros节点详解)
4. [ROS话题详解](#4-ros话题详解)
5. [安装指南](#5-安装指南)
6. [运行指南](#6-运行指南)
7. [调试指南](#7-调试指南)
8. [监视与可视化](#8-监视与可视化)
9. [常见问题解答](#9-常见问题解答)

---

## 1. 项目简介

### 1.1 项目概述

**pb2025_infantry_ws** 是 SMBU PolarBear 机器人战队为 RoboMaster 2025 赛季开发的步兵机器人 ROS 2 工作空间。该系统实现了完整的自瞄功能，包括：

- 串口通信：与下位机交互，获取云台状态，发送控制指令
- 视觉感知：通过工业相机检测敌方装甲板
- 目标跟踪：使用扩展卡尔曼滤波器（EKF）跟踪目标位置和速度
- 弹道补偿：计算考虑重力和空气阻力的弹道轨迹，输出云台控制指令

### 1.2 技术栈

- **操作系统**: Ubuntu 22.04
- **ROS版本**: ROS 2 Humble
- **构建系统**: colcon
- **编程语言**: C++ (节点实现), Python (launch文件)
- **视觉库**: OpenCV, OpenVINO
- **消息中间件**: DDS (FastDDS)

### 1.3 项目结构

```
pb2025_infantry_ws/
├── src/
│   ├── pb2025_infantry_bringup/      # 主启动包（launch文件和参数配置）
│   ├── pb2025_robot_description/     # 机器人URDF模型
│   ├── pb2025_rm_vision/             # 视觉处理包集合
│   │   ├── armor_detector_opencv/    # OpenCV检测器
│   │   ├── armor_detector_openvino/  # OpenVINO检测器
│   │   ├── adaptive_detector/        # 自适应融合检测器（实验性）
│   │   ├── armor_tracker/            # 装甲板跟踪器
│   │   ├── projectile_motion/        # 弹道补偿
│   │   └── pb2025_vision_bringup/    # 视觉子系统启动
│   ├── standard_robot_pp_ros2/       # 串口通信驱动
│   ├── dependencies/                 # 第三方依赖
│   │   └── hik_camera_ros2_driver/   # 海康相机驱动
│   ├── interfaces/                   # 自定义消息和服务定义
│   └── tools/                        # 辅助工具
│       └── rosbag2_composable_recorder/  # rosbag录制器
└── install/                          # 编译输出目录
```

**📖 视觉系统详细文档**: 关于视觉处理包的详细介绍，请参阅 [pb2025_rm_vision 完整文档](src/pb2025_rm_vision/README.md)

---

## 2. 系统架构

### 2.1 系统工作流程图

```mermaid
graph TB
    subgraph 硬件层
        Camera[海康工业相机]
        Controller[StandardRobot++下位机]
    end

    subgraph 驱动层
        CameraDriver[hik_camera_ros2_driver<br/>相机驱动节点]
        SerialDriver[standard_robot_pp_ros2<br/>串口驱动节点]
    end

    subgraph 视觉感知层
        Detector[armor_detector<br/>装甲板检测器<br/>OpenCV/OpenVINO]
    end

    subgraph 决策层
        Tracker[armor_tracker<br/>EKF跟踪器]
        Projectile[projectile_motion<br/>弹道补偿]
    end

    subgraph 控制层
        GimbalMgr[gimbal_manager<br/>云台管理器]
    end

    subgraph TF坐标系统
        JSP[joint_state_publisher<br/>关节状态发布器]
        RSP[robot_state_publisher<br/>机器人状态发布器]
    end

    subgraph 数据记录
        Recorder[rosbag_recorder<br/>数据录制器]
    end

    Camera -->|图像数据| CameraDriver
    Controller -->|串口数据| SerialDriver

    CameraDriver -->|/front_industrial_camera/image| Detector
    CameraDriver -->|/front_industrial_camera/camera_info| Detector

    Detector -->|/detector/armors| Tracker
    Tracker -->|/tracker/target| Projectile

    Projectile -->|/cmd_gimbal| GimbalMgr
    Projectile -->|/cmd_shoot| SerialDriver

    GimbalMgr -->|/cmd_gimbal_joint| SerialDriver
    SerialDriver -->|控制指令| Controller

    SerialDriver -->|/serial/gimbal_joint_state| JSP
    JSP -->|/joint_states| RSP
    RSP -->|TF树| Tracker
    RSP -->|TF树| Projectile

    SerialDriver -.触发录制.-> Recorder
    CameraDriver -.记录数据.-> Recorder

    style Detector fill:#e1f5ff
    style Tracker fill:#ffe1f5
    style Projectile fill:#fff5e1
```

### 2.2 数据流说明

1. **感知输入流**:
   - 相机捕获图像 → 检测器识别装甲板 → 跟踪器估计目标状态

2. **控制输出流**:
   - 弹道补偿计算射击参数 → 云台管理器转换指令 → 串口驱动发送至下位机

3. **状态反馈流**:
   - 下位机报告云台关节角度 → TF系统构建坐标树 → 跟踪器和弹道补偿使用坐标变换

### 2.3 坐标系统

系统使用多个坐标系完成三维定位：

```mermaid
graph LR
    odom[odom<br/>世界坐标系] --> base_link[base_link<br/>底盘中心]
    base_link --> gimbal_yaw[gimbal_yaw<br/>云台yaw轴]
    gimbal_yaw --> gimbal_pitch[gimbal_pitch<br/>云台pitch轴]
    gimbal_pitch --> camera[camera_optical_frame<br/>相机光心]

    odom -.虚拟坐标系.-> gimbal_pitch_odom[gimbal_pitch_odom<br/>跟踪参考系]

    style odom fill:#ffcccc
    style gimbal_pitch_odom fill:#ccffcc
    style camera fill:#ccccff
```

**关键坐标系说明**:
- `odom`: 固定世界坐标系，比赛开始时的机器人位置
- `gimbal_pitch_odom`: 跟踪器使用的参考系（云台pitch轴在odom系中的表示）
- `gimbal_pitch`: 弹道补偿使用的射手坐标系

---

## 3. ROS节点详解

### 3.1 串口通信节点

#### standard_robot_pp_ros2_node

**功能**: 与StandardRobot++下位机进行双向串口通信

**所属包**: `standard_robot_pp_ros2`

**源码位置**: `src/standard_robot_pp_ros2/src/standard_robot_pp_ros2.cpp`

**实现原理**:
1. 使用自定义串口协议（帧头+CRC校验）收发数据
2. 解析下位机上报的IMU、云台关节角度、裁判系统数据
3. 将视觉目标信息和云台控制指令打包发送给下位机
4. 根据裁判系统状态触发rosbag录制（倒计时5秒开始，比赛结束停止）

**发布的话题**:
| 话题名称 | 消息类型 | 更新频率 | 说明 |
|---------|---------|---------|------|
| `/serial/gimbal_joint_state` | `sensor_msgs/msg/JointState` | 200Hz | 云台yaw和pitch关节角度 |
| `/serial/imu` | `sensor_msgs/msg/Imu` | 200Hz | 云台IMU数据 |
| `/referee/game_status` | `pb_rm_interfaces/msg/GameStatus` | 10Hz | 比赛状态和时间 |
| `/referee/robot_status` | `pb_rm_interfaces/msg/RobotStatus` | 10Hz | 机器人血量、弹速、位置 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/cmd_gimbal_joint` | `sensor_msgs/msg/JointState` | 云台关节位置控制指令 |
| `/cmd_shoot` | `example_interfaces/msg/UInt8` | 射击触发指令 |
| `/tracker/target` | `auto_aim_interfaces/msg/Target` | 视觉跟踪目标信息（发送给下位机） |

**关键参数** (在`node_params.yaml`中):
```yaml
standard_robot_pp_ros2:
  ros__parameters:
    device_name: /dev/ttyACM0        # 串口设备名称
    baud_rate: 115200                # 波特率
    set_detector_color: true         # 根据机器人ID自动设置检测颜色
    record_rosbag: false             # 是否根据比赛状态自动录制rosbag
    debug: false                     # 调试模式
```

**新手提示**:
- 如果提示"无权限打开串口"，运行 `./script/create_udev_rules.sh` 配置udev规则
- `set_detector_color: true` 会根据裁判系统报告的机器人颜色自动设置检测器颜色参数

---

#### gimbal_manager_node

**功能**: 将高层云台控制指令转换为关节角度指令

**所属包**: `standard_robot_pp_ros2`

**源码位置**: `src/standard_robot_pp_ros2/src/gimbal_manager.cpp`

**实现原理**:
- 接收两种控制模式：绝对角度模式（ABSOLUTE_ANGLE）和速度模式（VELOCITY）
- 速度模式下对速度进行积分转换为角度
- 限制角度范围防止机械限位

**发布的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/cmd_gimbal_joint` | `sensor_msgs/msg/JointState` | 云台关节角度指令 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/cmd_gimbal` | `pb_rm_interfaces/msg/GimbalCmd` | 高层云台控制指令 |

---

### 3.2 相机驱动节点

#### hik_camera_ros2_driver_node

**功能**: 海康威视工业相机ROS 2驱动

**所属包**: `hik_camera_ros2_driver`

**源码位置**: `src/dependencies/hik_camera_ros2_driver/src/hik_camera_node.cpp`

**实现原理**:
1. 使用海康SDK (MVS) 初始化相机
2. 设置相机参数（帧率、曝光、增益）
3. 持续采集图像并发布为ROS消息
4. 同时发布相机标定参数（从YAML文件加载）

**发布的话题**:
| 话题名称 | 消息类型 | 更新频率 | 说明 |
|---------|---------|---------|------|
| `/front_industrial_camera/image` | `sensor_msgs/msg/Image` | 165Hz | 原始相机图像 |
| `/front_industrial_camera/camera_info` | `sensor_msgs/msg/CameraInfo` | 165Hz | 相机标定参数 |

**关键参数**:
```yaml
hik_camera_ros2_driver:
  ros__parameters:
    camera_name: "front_industrial_camera"
    pixel_format: "BayerRG8"         # 像素格式：RGB8Packed 或 BayerRG8
    acquisition_frame_rate: 165.0    # 帧率（Hz）
    exposure_time: 1500              # 曝光时间（微秒）
    gain: 12.0                       # 增益（dB）
```

**参数调优建议**:
- **明亮环境**: 降低`exposure_time`和`gain`，避免过曝
- **昏暗环境**: 适当提高`exposure_time`和`gain`，但注意运动模糊
- **降低数据量**: 减少`acquisition_frame_rate`可以减小rosbag体积

---

### 3.3 视觉检测节点

#### armor_detector_opencv_node

**功能**: 基于传统计算机视觉的装甲板检测器

**所属包**: `armor_detector_opencv`

**源码位置**: `src/pb2025_rm_vision/armor_detector_opencv/src/detector_node.cpp`

**实现原理**:

```mermaid
graph LR
    A[原始图像] --> B[颜色二值化]
    B --> C[轮廓检测]
    C --> D[灯条筛选]
    D --> E[灯条配对]
    E --> F[装甲板分类]
    F --> G[PnP求解3D位姿]
    G --> H[发布装甲板消息]

    style B fill:#ffe1e1
    style D fill:#e1ffe1
    style F fill:#e1e1ff
```

**算法步骤**:
1. **颜色二值化**: 根据敌方颜色（红/蓝）进行通道相减和阈值化
2. **轮廓检测**: 使用OpenCV `findContours` 查找连通区域
3. **灯条筛选**: 根据面积、长宽比、倾角筛选灯条
4. **灯条配对**: 搜索左右对称、距离合理的灯条对
5. **装甲板分类**: 使用SVM分类器识别装甲板数字
6. **PnP求解**: 根据装甲板四点和相机标定参数求解3D位姿

**发布的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | 检测到的装甲板（3D位姿） |
| `/detector/marker` | `visualization_msgs/msg/MarkerArray` | RViz可视化标记 |
| `/detector/debug_img` | `sensor_msgs/msg/Image` | 调试图像（debug=true时） |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/front_industrial_camera/image` | `sensor_msgs/msg/Image` | 相机图像 |
| `/front_industrial_camera/camera_info` | `sensor_msgs/msg/CameraInfo` | 相机标定 |

**关键参数**:
```yaml
armor_detector_opencv:
  ros__parameters:
    detect_color: 0                  # 0=红色, 1=蓝色
    binary_thres: 80                 # 二值化阈值
    light.min_ratio: 0.1             # 灯条最小长宽比
    armor.min_light_ratio: 0.8       # 装甲板灯条对称性阈值
    classifier_threshold: 0.25       # 数字分类器置信度阈值
    debug: true                      # 启用调试可视化
```

**适用场景**:
- 光照稳定的室内环境
- 装甲板清晰可见，无遮挡
- 对延迟要求高（处理速度快）

**📖 详细文档**: 更多信息请参阅 [OpenCV Detector 完整文档](src/pb2025_rm_vision/armor_detector_opencv/README.md)

---

#### armor_detector_openvino_node

**功能**: 基于深度学习的装甲板检测器（YOLO架构）

**所属包**: `armor_detector_openvino`

**源码位置**: `src/pb2025_rm_vision/armor_detector_openvino/src/openvino_detector_node.cpp`

**实现原理**:

```mermaid
graph LR
    A[原始图像] --> B[预处理<br/>归一化/缩放]
    B --> C[ONNX模型推理<br/>OpenVINO]
    C --> D[NMS后处理]
    D --> E[PnP求解3D位姿]
    E --> F[发布装甲板消息]

    style C fill:#ffe1ff
```

**算法步骤**:
1. **图像预处理**: 缩放至模型输入尺寸，归一化
2. **模型推理**: OpenVINO加载ONNX模型进行前向传播
3. **NMS后处理**: 非极大值抑制去除重复检测
4. **PnP求解**: 根据检测框四点求解3D位姿

**发布的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | 检测到的装甲板（3D位姿） |
| `/detector/marker` | `visualization_msgs/msg/MarkerArray` | RViz可视化标记 |
| `/detector/debug_img` | `sensor_msgs/msg/Image` | 调试图像（debug_mode=true时） |

**订阅的话题**: 同OpenCV检测器

**关键参数**:
```yaml
armor_detector_openvino:
  ros__parameters:
    detect_color: 0
    detector:
      model_path: $(find-pkg-share armor_detector_openvino)/model/opt-1208-001.onnx
      device_type: "CPU"             # 推理设备：CPU/GPU
      confidence_threshold: 0.25     # 置信度阈值
      nms_threshold: 0.3             # NMS IoU阈值
      top_k: 128                     # 最多保留检测数量
    debug_mode: false                # 调试模式（当前版本有bug，建议设为false）
```

**适用场景**:
- 光照复杂多变的环境（强光/逆光/阴影）
- 装甲板部分遮挡或角度刁钻
- 对鲁棒性要求高

**性能对比**:

| 特性 | OpenCV检测器 | OpenVINO检测器 |
|-----|-------------|---------------|
| 延迟 | ~5ms | ~15ms |
| 鲁棒性 | 中等 | 高 |
| 复杂光照 | 较差 | 优秀 |
| CPU占用 | 低 | 中等 |
| 需要训练 | 否（规则） | 是（模型） |

**📖 详细文档**: 更多信息请参阅 [OpenVINO Detector 完整文档](src/pb2025_rm_vision/armor_detector_openvino/README.md)

---

#### adaptive_detector_node（高性能异步融合）

**功能**: 自适应融合检测器，使用异步处理和帧跳过技术，根据光照条件智能调度OpenCV/OpenVINO检测器

**所属包**: `adaptive_detector`

**源码位置**: `src/pb2025_rm_vision/adaptive_detector/src/adaptive_detector_node.cpp`

**实现原理**:

```mermaid
graph TD
    A[相机图像 100Hz] --> B[OpenCV检测器<br/>每帧处理]
    A --> C[OpenVINO检测器<br/>帧跳过采样]
    A --> D[光照评估<br/>~0.5ms]

    B --> E[立即发布结果]
    C --> F[缓存结果]
    D --> G[动态采样率]

    G --> C
    E --> H[自适应融合节点]
    F --> H

    H --> I{状态机}
    I -->|NORMAL| J[输出OpenCV<br/>~100 FPS]
    I -->|OPENVINO_PRIMARY| K[输出OpenVINO<br/>~100 FPS]
    I -->|TARGET_LOST| L[恢复模式<br/>~100 FPS]

    style B fill:#e1ffe1
    style C fill:#ffe1ff
    style H fill:#fff5e1
```

**核心特性**:
- **异步处理**: 移除消息同步器，OpenCV结果立即发布，无等待
- **自适应采样**: OpenVINO采样率根据光照动态调整（5-20 Hz）
- **三状态机**:
  - **NORMAL**: OpenCV主力，OpenVINO后台监控（5-20 Hz）
  - **OPENVINO_PRIMARY**: OpenCV连续漏检时切换，OpenVINO加速至50 Hz
  - **TARGET_LOST**: 目标丢失恢复模式，OpenVINO 20 Hz搜索
- **光照驱动**: 暗光自动提高OpenVINO采样率，明亮环境降低开销

**性能提升**:
- 帧率: 40 Hz → **~100 Hz** (2.5倍提升)
- OpenVINO开销: 100% → **5-20%** (自适应)
- 延迟: ~25ms → **~10ms**

**发布的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | 融合后的检测结果 |
| `/adaptive_detector/debug_img` | `sensor_msgs/msg/Image` | 调试图像（显示当前模式和指标） |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/detector/image` | `sensor_msgs/msg/Image` | 相机图像（用于光照评估） |
| `/opencv/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenCV检测结果 |
| `/openvino/detector/armors` | `auto_aim_interfaces/msg/Armors` | OpenVINO检测结果 |

**关键参数**:
```yaml
adaptive_detector:
  ros__parameters:
    brightness_low_threshold: 50.0   # 低亮度阈值（暗光判定）
    brightness_high_threshold: 200.0 # 高亮度阈值（明亮判定）
    std_threshold: 30.0              # 对比度阈值
    downsample_ratio: 4              # 光照评估降采样比例
    glare_threshold: 240             # 眩光检测阈值
    debug: true                      # 调试可视化（显示FPS和模式）
```

**使用方法**:
```bash
# 方法1: 通过主启动文件（推荐）
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True

# 方法2: 独立启动
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

**Debug显示**:
- 右上角显示: `XX.X FPS | OPENCV/OPENVINO/RECOVERY`
- 左侧显示: 当前模式、亮度、OpenVINO采样率、检测数量

**📖 详细文档**: 更多信息请参阅 [Adaptive Detector 完整文档](src/pb2025_rm_vision/adaptive_detector/README.md)

---

### 3.4 跟踪节点

#### armor_tracker_node

**功能**: 使用扩展卡尔曼滤波器（EKF）跟踪目标机器人

**所属包**: `armor_tracker`

**源码位置**: `src/pb2025_rm_vision/armor_tracker/src/tracker_node.cpp`

**实现原理**:

```mermaid
graph TD
    A[接收检测装甲板] --> B[数据关联<br/>最近邻匹配]
    B --> C{是否已有跟踪器?}
    C -->|是| D[EKF预测<br/>状态外推]
    C -->|否| E[创建新跟踪器]
    D --> F[EKF更新<br/>融合观测]
    E --> F
    F --> G[发布目标状态]

    style D fill:#e1f5ff
    style F fill:#ffe1f5
```

**状态向量**:
```
X = [px, py, pz,        # 机器人中心位置
     vx, vy, vz,        # 机器人中心速度
     yaw, v_yaw,        # 云台yaw角度和角速度
     r]                 # 装甲板旋转半径
```

**工作流程**:
1. **坐标变换**: 将检测器输出的装甲板位姿转换到 `gimbal_pitch_odom` 坐标系
2. **数据关联**: 计算观测与现有跟踪器的距离和yaw差异，最近邻匹配
3. **EKF预测**: 根据运动模型预测下一时刻状态
4. **EKF更新**: 融合观测值修正预测状态
5. **状态发布**: 输出机器人中心位置、速度、yaw、装甲板数量等信息

**发布的话题**:
| 话题名称 | 消息类型 | 更新频率 | 说明 |
|---------|---------|---------|------|
| `/tracker/target` | `auto_aim_interfaces/msg/Target` | ~100Hz | 跟踪目标状态 |
| `/tracker/info` | `auto_aim_interfaces/msg/TrackerInfo` | ~100Hz | 调试信息 |
| `/tracker/marker` | `visualization_msgs/msg/MarkerArray` | ~100Hz | RViz可视化 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/detector/armors` | `auto_aim_interfaces/msg/Armors` | 检测到的装甲板 |

**关键参数**:
```yaml
armor_tracker:
  ros__parameters:
    target_frame: gimbal_pitch_odom  # 跟踪参考坐标系
    max_armor_distance: 10.0         # 有效检测最大距离（米）

    ekf:
      sigma2_q_xyz: 0.05             # 位置过程噪声方差
      sigma2_q_yaw: 5.0              # yaw过程噪声方差
      sigma2_q_r: 80.0               # 半径过程噪声方差
      r_xyz_factor: 0.0004           # 位置观测噪声系数
      r_yaw: 0.003                   # yaw观测噪声

    tracker:
      max_match_distance: 0.5        # 数据关联最大距离（米）
      max_match_yaw_diff: 1.0        # 数据关联最大yaw差（弧度）
      tracking_thres: 5              # 进入跟踪状态的帧数阈值
      lost_time_thres: 1.0           # 丢失判定时间阈值（秒）
```

**参数调优建议**:
- **过程噪声大** → 相信观测，跟踪抖动但响应快
- **过程噪声小** → 相信预测，跟踪平滑但反应慢
- **观测噪声大** → 相信预测，对错误检测鲁棒
- **观测噪声小** → 相信观测，跟踪精度高

**服务**:
| 服务名称 | 服务类型 | 说明 |
|---------|---------|------|
| `/tracker/reset` | `std_srvs/srv/Trigger` | 重置跟踪器状态 |

**📖 详细文档**: 更多信息请参阅 [Armor Tracker 完整文档](src/pb2025_rm_vision/armor_tracker/README.md)

---

### 3.5 弹道补偿节点

#### projectile_motion_node

**功能**: 计算弹道轨迹，补偿重力和空气阻力，输出云台控制指令

**所属包**: `projectile_motion`

**源码位置**: `src/pb2025_rm_vision/projectile_motion/src/projectile_motion_node.cpp`

**实现原理**:

```mermaid
graph TD
    A[接收跟踪目标] --> B[目标运动预测<br/>位置外推]
    B --> C[装甲板选择<br/>最优击打点]
    C --> D{弹道求解器类型}
    D -->|gravity| E[仅重力模型<br/>解析解]
    D -->|gaf| F[重力+空阻模型<br/>迭代求解]
    E --> G[计算云台角度]
    F --> G
    G --> H[坐标变换到云台系]
    H --> I[发布云台指令和射击指令]

    style E fill:#e1ffe1
    style F fill:#ffe1e1
```

**工作流程**:
1. **目标预测**: 根据目标速度和预设飞行时间预测目标未来位置
2. **装甲板选择**:
   - 对于旋转云台（2/3/4个装甲板），预测每个装甲板的未来位置
   - 选择距离云台指向角度最近的装甲板作为击打目标
3. **弹道求解**:
   - **gravity模式**: 仅考虑重力，使用解析公式直接求解
   - **gaf模式**: 考虑重力和空气阻力，使用迭代法求解
4. **坐标变换**: 将目标点从 `gimbal_pitch_odom` 转换到 `gimbal_pitch` 系
5. **指令发布**: 输出云台pitch/yaw角度和射击触发信号

**发布的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/cmd_gimbal` | `pb_rm_interfaces/msg/GimbalCmd` | 云台控制指令（绝对角度） |
| `/cmd_shoot` | `example_interfaces/msg/UInt8` | 射击触发（1=开火，0=停火） |
| `/aiming_marker` | `visualization_msgs/msg/Marker` | 瞄准点可视化 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/tracker/target` | `auto_aim_interfaces/msg/Target` | 跟踪目标状态 |

**关键参数**:
```yaml
projectile_motion:
  ros__parameters:
    projectile:
      offset_pitch: 0.0              # pitch轴偏移量（弧度）
      offset_yaw: 0.0                # yaw轴偏移量（弧度）
      offset_time: 0.1               # 预测时间偏移（秒）
      initial_speed: 20.0            # 弹丸初速度（米/秒）
      target_frame: "gimbal_pitch"   # 射手坐标系
      solver_type: "gravity"         # 求解器类型：gravity 或 gaf
      friction: 0.001                # 空气阻力系数（gaf模式）
```

**参数标定流程**:
1. **初速度标定**: 使用测速仪测量实际弹速，填入 `initial_speed`
2. **机械偏差标定**:
   - 固定云台对准静止目标
   - 观察实际落点与瞄准点偏差
   - 调整 `offset_pitch` 和 `offset_yaw` 补偿机械误差
3. **预测时间标定**:
   - 对移动目标射击，观察命中率
   - 适当调整 `offset_time` 补偿系统延迟

---

### 3.6 TF系统节点

#### joint_state_publisher

**功能**: 聚合多个关节状态源，发布统一的关节状态

**所属包**: `joint_state_publisher`（ROS官方包）

**实现原理**:
- 订阅配置的关节状态源列表
- 合并所有关节状态到单个消息
- 以固定频率发布

**发布的话题**:
| 话题名称 | 消息类型 | 更新频率 | 说明 |
|---------|---------|---------|------|
| `/joint_states` | `sensor_msgs/msg/JointState` | 200Hz | 聚合后的关节状态 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/serial/gimbal_joint_state` | `sensor_msgs/msg/JointState` | 云台动态关节 |

**关键参数**:
```yaml
joint_state_publisher:
  ros__parameters:
    source_list: ["serial/gimbal_joint_state"]
    rate: 200                        # 发布频率（Hz）
```

---

#### robot_state_publisher

**功能**: 根据URDF模型和关节状态发布TF树

**所属包**: `robot_state_publisher`（ROS官方包）

**实现原理**:
1. 解析URDF机器人模型
2. 根据关节状态计算动态坐标变换
3. 发布静态变换（固定连杆）和动态变换（可动关节）

**发布的话题**:
| 话题名称 | 消息类型 | 更新频率 | 说明 |
|---------|---------|---------|------|
| `/tf` | `tf2_msgs/msg/TFMessage` | 200Hz | 动态坐标变换 |
| `/tf_static` | `tf2_msgs/msg/TFMessage` | 一次性 | 静态坐标变换 |

**订阅的话题**:
| 话题名称 | 消息类型 | 说明 |
|---------|---------|------|
| `/joint_states` | `sensor_msgs/msg/JointState` | 关节位置 |

**新手提示**:
- TF树是整个系统的坐标基础，必须正确发布才能进行坐标变换
- 使用 `ros2 run tf2_tools view_frames` 可视化TF树结构

---

### 3.7 数据记录节点

#### rosbag_recorder_node

**功能**: 可通过服务控制的rosbag录制器

**所属包**: `rosbag2_composable_recorder`

**源码位置**: `src/tools/rosbag2_composable_recorder/src/composable_recorder.cpp`

**实现原理**:
- 作为可组合节点（Composable Node）运行
- 通过服务接口启动/停止录制
- 支持话题列表配置、存储格式选择、分段录制

**发布的话题**: 无

**订阅的话题**: 根据参数配置动态订阅

**服务**:
| 服务名称 | 服务类型 | 说明 |
|---------|---------|------|
| `/start_recording` | `std_srvs/srv/Trigger` | 开始录制 |
| `/stop_recording` | `std_srvs/srv/Trigger` | 停止录制 |

**关键参数**:
```yaml
rosbag_recorder:
  ros__parameters:
    bag_prefix: "rosbag_infantry_"   # 文件名前缀
    topics:                          # 要录制的话题列表
      - /serial/gimbal_joint_state
      - /front_industrial_camera/image
      - /front_industrial_camera/camera_info
    storage_id: "sqlite3"            # 存储格式
    max_bagfile_duration: 15         # 分段录制时长（秒）
    start_recording_immediately: false  # 是否立即开始录制
```

**自动录制机制**:
当 `standard_robot_pp_ros2.record_rosbag: true` 时：
1. 裁判系统报告比赛状态为"倒计时5秒"时自动调用 `/start_recording`
2. 比赛结束时自动调用 `/stop_recording`

**新手提示**:
- 图像话题数据量大，长时间录制会占用大量磁盘空间
- 可以降低相机帧率或使用压缩图像话题减小文件体积

---

## 4. ROS话题详解

### 4.1 话题分类

系统话题按功能分为以下类别：

```mermaid
mindmap
  root((ROS话题))
    传感器数据
      相机图像
      相机标定
      IMU
      关节状态
    检测结果
      装甲板检测
      可视化标记
    跟踪结果
      目标状态
      跟踪信息
    控制指令
      云台控制
      射击控制
    裁判系统
      比赛状态
      机器人状态
      其他数据
```

### 4.2 传感器数据话题

#### `/front_industrial_camera/image`

**消息类型**: `sensor_msgs/msg/Image`

**发布者**: `hik_camera_ros2_driver_node`

**订阅者**: `armor_detector_opencv_node` / `armor_detector_openvino_node` / `adaptive_detector_node`

**更新频率**: 165Hz（可配置）

**消息结构**:
```
std_msgs/Header header
  uint32 seq
  time stamp
  string frame_id           # "front_industrial_camera_optical_frame"
uint32 height               # 图像高度（像素）
uint32 width                # 图像宽度（像素）
string encoding             # "rgb8" 或 "bayer_rggb8"
uint8 is_bigendian
uint32 step                 # 一行图像字节数
uint8[] data                # 原始图像数据
```

**用途**: 视觉系统的输入源，所有检测器的基础

---

#### `/front_industrial_camera/camera_info`

**消息类型**: `sensor_msgs/msg/CameraInfo`

**发布者**: `hik_camera_ros2_driver_node`

**订阅者**: `armor_detector_opencv_node` / `armor_detector_openvino_node`

**更新频率**: 165Hz（与图像同步）

**消息结构**:
```
std_msgs/Header header
uint32 height
uint32 width
float64[9] K                # 相机内参矩阵（3x3）
float64[12] P               # 投影矩阵（3x4）
float64[] D                 # 畸变系数
```

**用途**: 用于PnP算法将2D检测框转换为3D位姿

**新手提示**: 相机标定文件位于 `src/pb2025_infantry_bringup/params/camera_info.yaml`

---

#### `/serial/gimbal_joint_state`

**消息类型**: `sensor_msgs/msg/JointState`

**发布者**: `standard_robot_pp_ros2_node`

**订阅者**: `joint_state_publisher`

**更新频率**: 200Hz

**消息结构**:
```
std_msgs/Header header
string[] name               # ["yaw_joint", "pitch_joint"]
float64[] position          # 关节角度（弧度）
float64[] velocity          # 关节速度（弧度/秒）
```

**用途**:
- 提供云台实时姿态
- 驱动TF树的动态变换
- 用于坐标系转换

---

#### `/serial/imu`

**消息类型**: `sensor_msgs/msg/Imu`

**发布者**: `standard_robot_pp_ros2_node`

**订阅者**: （当前未使用，预留）

**更新频率**: 200Hz

**用途**: 未来可用于云台姿态融合或底盘定位

---

### 4.3 检测结果话题

#### `/detector/armors`

**消息类型**: `auto_aim_interfaces/msg/Armors`

**发布者**: `armor_detector_opencv_node` / `armor_detector_openvino_node` / `adaptive_detector_node`

**订阅者**: `armor_tracker_node`

**更新频率**: ~100Hz

**消息结构**:
```
std_msgs/Header header
  time stamp
  string frame_id           # "front_industrial_camera_optical_frame"
Armor[] armors              # 装甲板数组

# 单个装甲板：
string number               # "1", "2", "3", "4", "5", "outpost", "base"
string color                # "red" 或 "blue"
string type                 # "small" 或 "large"
geometry_msgs/Point position  # 3D位置（相机系）
geometry_msgs/Quaternion orientation  # 3D姿态
float32 distance            # 距离（米）
```

**用途**:
- 视觉检测的输出
- 跟踪器的输入
- 包含装甲板的3D位姿信息

---

#### `/detector/marker`

**消息类型**: `visualization_msgs/msg/MarkerArray`

**发布者**: 所有检测器

**订阅者**: RViz

**更新频率**: ~100Hz

**用途**: 在RViz中可视化检测到的装甲板（3D框和文字标签）

---

#### `/detector/debug_img`

**消息类型**: `sensor_msgs/msg/Image`

**发布者**: 所有检测器（debug模式）

**订阅者**: RViz Image插件

**更新频率**: ~100Hz

**用途**: 显示检测过程中间结果（二值图、检测框、分类结果等）

**话题变体**:
- `/opencv/detector/debug_img`: OpenCV检测器调试图
- `/openvino/detector/debug_img`: OpenVINO检测器调试图
- `/adaptive_detector/debug_img`: 自适应融合检测器调试图

---

### 4.4 跟踪结果话题

#### `/tracker/target`

**消息类型**: `auto_aim_interfaces/msg/Target`

**发布者**: `armor_tracker_node`

**订阅者**: `projectile_motion_node`, `standard_robot_pp_ros2_node`

**更新频率**: ~100Hz

**消息结构**:
```
std_msgs/Header header
  time stamp
  string frame_id           # "gimbal_pitch_odom"
bool tracking               # 是否正在跟踪
string id                   # 目标机器人ID（如"red_1"）
int32 armors_num            # 装甲板数量（2/3/4）
geometry_msgs/Point position     # 机器人中心位置
geometry_msgs/Vector3 velocity   # 机器人中心速度
float64 yaw                 # 云台yaw角度（弧度）
float64 v_yaw               # 云台角速度（弧度/秒）
float64 radius_1            # 装甲板旋转半径1（米）
float64 radius_2            # 装甲板旋转半径2（米）
float64 dz                  # 装甲板高度差（4装甲板）
```

**用途**:
- 跟踪器输出的目标完整状态
- 弹道补偿节点的输入
- 下位机上报给裁判系统（预留）

**新手理解**:
- `position` 和 `velocity`: 目标机器人的中心位置和速度
- `yaw` 和 `v_yaw`: 目标云台的朝向和旋转速度
- `radius_1/2`: 装甲板绕机器人中心旋转的半径（用于预测旋转云台）

---

#### `/tracker/info`

**消息类型**: `auto_aim_interfaces/msg/TrackerInfo`

**发布者**: `armor_tracker_node`

**订阅者**: （调试工具）

**用途**: 跟踪器内部状态调试信息

---

#### `/tracker/marker`

**消息类型**: `visualization_msgs/msg/MarkerArray`

**发布者**: `armor_tracker_node`

**订阅者**: RViz

**用途**: 可视化跟踪器状态（目标位置、速度矢量、预测轨迹）

---

### 4.5 控制指令话题

#### `/cmd_gimbal`

**消息类型**: `pb_rm_interfaces/msg/GimbalCmd`

**发布者**: `projectile_motion_node`

**订阅者**: `gimbal_manager_node`

**更新频率**: ~100Hz

**消息结构**:
```
uint8 ABSOLUTE_ANGLE = 0
uint8 VELOCITY = 1

uint8 pitch_type            # 控制模式
uint8 yaw_type

Gimbal position
  float32 pitch             # pitch角度（弧度）
  float32 yaw               # yaw角度（弧度）

GimbalVelocity velocity
  float32 pitch             # pitch速度（弧度/秒）
  float32 yaw               # yaw速度（弧度/秒）
  float32 pitch_range       # pitch速度范围
  float32 yaw_range         # yaw速度范围
```

**用途**: 弹道补偿计算出的云台控制指令

---

#### `/cmd_gimbal_joint`

**消息类型**: `sensor_msgs/msg/JointState`

**发布者**: `gimbal_manager_node`

**订阅者**: `standard_robot_pp_ros2_node`

**用途**: 云台关节角度指令（发送给下位机）

---

#### `/cmd_shoot`

**消息类型**: `example_interfaces/msg/UInt8`

**发布者**: `projectile_motion_node`

**订阅者**: `standard_robot_pp_ros2_node`

**消息值**:
- `0`: 停止射击
- `1`: 触发射击

**用途**: 射击触发信号

---

### 4.6 裁判系统话题

#### `/referee/game_status`

**消息类型**: `pb_rm_interfaces/msg/GameStatus`

**发布者**: `standard_robot_pp_ros2_node`

**订阅者**: （rosbag录制触发逻辑）

**更新频率**: 1Hz

**消息结构**:
```
uint8 game_type             # 比赛类型
uint8 game_progress         # 比赛阶段（未开始/准备/倒计时/比赛中/结算）
uint16 stage_remain_time    # 当前阶段剩余时间（秒）
```

**用途**:
- 触发自动录制rosbag
- 比赛状态监控

---

#### `/referee/robot_status`

**消息类型**: `pb_rm_interfaces/msg/RobotStatus`

**发布者**: `standard_robot_pp_ros2_node`

**更新频率**: 10Hz

**消息结构**:
```
uint8 robot_id              # 机器人ID
uint16 current_HP           # 当前血量
uint16 shooter_heat         # 枪口热量
uint16 shooter_heat_limit   # 热量上限
uint16 shooter_cooling_rate # 冷却速度
float32 chassis_power_limit # 底盘功率限制
```

**用途**:
- 下位机根据热量判断是否可以射击
- 底盘功率控制

---

其他裁判系统话题（详见消息定义）:
- `/referee/event_data`: 场地事件（补给站、增益点等）
- `/referee/all_robot_hp`: 所有机器人血量
- `/referee/ground_robot_position`: 机器人位置（小地图）
- `/referee/rfid_status`: RFID交互区状态
- `/referee/buff`: Buff状态

---

## 5. 安装指南

### 5.1 系统要求

- **操作系统**: Ubuntu 22.04 LTS
- **ROS版本**: ROS 2 Humble Hawksbill
- **硬件要求**:
  - CPU: Intel Core i5或更高（推荐i7+）
  - RAM: 至少8GB（推荐16GB+）
  - 存储: 至少20GB可用空间
  - GPU: 可选（用于OpenVINO GPU加速）

### 5.2 安装ROS 2 Humble

```bash
# 添加ROS 2 apt仓库
sudo apt update && sudo apt install -y software-properties-common
sudo add-apt-repository universe
sudo apt update && sudo apt install curl -y
sudo curl -sSL https://raw.githubusercontent.com/ros/rosdistro/master/ros.key -o /usr/share/keyrings/ros-archive-keyring.gpg

echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/ros-archive-keyring.gpg] http://packages.ros.org/ros2/ubuntu $(. /etc/os-release && echo $UBUNTU_CODENAME) main" | sudo tee /etc/apt/sources.list.d/ros2.list > /dev/null

# 安装ROS 2 Humble桌面版（包含RViz等工具）
sudo apt update
sudo apt install -y ros-humble-desktop

# 安装开发工具
sudo apt install -y \
  python3-colcon-common-extensions \
  python3-rosdep \
  python3-vcstool \
  git-lfs
```

### 5.3 克隆工作空间

```bash
# 克隆主仓库
cd ~
git clone https://github.com/SMBU-PolarBear-Robotics-Team/pb2025_infantry_ws.git
cd pb2025_infantry_ws

# 使用vcstool导入所有依赖（从dependencies.repos）
vcs import --recursive . < dependencies.repos

# 初始化git-lfs（用于大文件）
git lfs install
git lfs pull
```

### 5.4 安装依赖

```bash
# 初始化rosdep
sudo rosdep init  # 如果已初始化过会报错，可忽略
rosdep update

# 安装ROS包依赖
cd ~/pb2025_infantry_ws
rosdep install -r --from-paths src --ignore-src --rosdistro humble -y
```

### 5.5 安装OpenVINO（可选）

如果使用OpenVINO检测器，需要安装OpenVINO 2023.3：

```bash
# 运行项目提供的安装脚本
cd ~/pb2025_infantry_ws
chmod +x install_openvino.sh
./install_openvino.sh

# 验证安装
source ~/pb2025_infantry_ws/test_openvino.sh
```

详细步骤见 `QUICKSTART_OPENVINO.md`。

### 5.6 配置串口权限

```bash
# 运行udev配置脚本（一次性操作）
cd ~/pb2025_infantry_ws/src/standard_robot_pp_ros2/script
sudo chmod +x create_udev_rules.sh
./create_udev_rules.sh

# 重新插拔USB设备使规则生效
```

### 5.7 编译工作空间

```bash
cd ~/pb2025_infantry_ws

# 使用symlink-install编译（推荐，支持热重载参数文件）
colcon build --symlink-install \
  --cmake-args -DCMAKE_BUILD_TYPE=Release \
  --parallel-workers 10

# 编译完成后source环境
source install/setup.bash

# 建议将source命令添加到~/.bashrc自动加载
echo "source ~/pb2025_infantry_ws/install/setup.bash" >> ~/.bashrc
```

**常见编译问题**:
- **内存不足**: 减少 `--parallel-workers` 数量
- **依赖缺失**: 检查 `rosdep install` 输出，手动安装缺失的包
- **OpenVINO错误**: 确保正确安装OpenVINO并source环境变量

---

## 6. 运行指南

### 6.1 完整系统启动

```bash
# Source环境（每次新终端都需要）
source ~/pb2025_infantry_ws/install/setup.bash

# 启动完整系统（默认OpenCV检测器）
ros2 launch pb2025_infantry_bringup bringup.launch.py

# 启动并使用OpenVINO检测器
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=openvino

# 启动自适应融合模式（推荐，高性能）
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True

# 启动并打开RViz可视化
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=opencv \
  use_rviz:=True
```

**Launch参数说明**:
- `detector`: 选择检测器 (`opencv`, `openvino`, 或 `adaptive`)
- `use_rviz`: 启动RViz可视化 (`True` 或 `False`)
- `use_sim_time`: 使用仿真时间（rosbag回放时设为`True`）
- `use_composition`: 使用组合节点（单进程模式，降低通信开销）
- `use_hik_camera`: 是否启动相机驱动（rosbag回放时设为`False`）
- `params_file`: 自定义参数文件路径（必须是绝对路径）

### 6.2 模块化启动

#### 仅启动相机

```bash
ros2 launch hik_camera_ros2_driver hik_camera_launch.py \
  params_file:=/home/你的用户名/pb2025_infantry_ws/src/pb2025_infantry_bringup/params/node_params.yaml
```

#### 仅启动串口通信

```bash
ros2 launch standard_robot_pp_ros2 standard_robot_pp_ros2.launch.py \
  use_rviz:=True \
  params_file:=/home/你的用户名/pb2025_infantry_ws/src/pb2025_infantry_bringup/params/node_params.yaml
```

#### 仅启动视觉管道

```bash
ros2 launch pb2025_vision_bringup rm_vision_reality_launch.py \
  use_composition:=True \
  use_rviz:=True \
  params_file:=/home/你的用户名/pb2025_infantry_ws/src/pb2025_infantry_bringup/params/node_params.yaml
```

#### 启动自适应融合系统（高性能模式）

```bash
# 推荐: 通过主启动文件
ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=adaptive use_rviz:=True

# 或独立启动
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

**性能对比**:
| 模式 | 帧率 | OpenVINO开销 | 适用场景 |
|------|------|-------------|---------|
| OpenCV only | ~100 Hz | 0% | 正常光照，最高速度 |
| OpenVINO only | ~40 Hz | 100% | 暗光场景，低速度 |
| **Adaptive** | **~100 Hz** | **5-20%** | **所有场景，最佳平衡** |

### 6.3 使用rosbag测试

#### 播放rosbag

```bash
# 终端1: 播放rosbag并发布仿真时钟
ros2 bag play 你的rosbag文件.bag --clock

# 终端2: 启动系统（禁用相机，启用sim_time）
source ~/pb2025_infantry_ws/install/setup.bash
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  use_composition:=False \
  use_rviz:=True \
  use_sim_time:=True \
  use_hik_camera:=False \
  use_robot_state_pub:=True
```

**重要**:
- 必须使用 `--clock` 参数播放bag，否则时间戳不同步
- 所有节点必须设置 `use_sim_time:=True`

#### 录制rosbag

**手动录制**:
```bash
ros2 bag record -o infantry_$(date +%Y%m%d_%H%M%S) \
  /serial/gimbal_joint_state \
  /front_industrial_camera/image \
  /front_industrial_camera/camera_info \
  /detector/armors \
  /tracker/target \
  --compression-mode file \
  --compression-format zstd \
  -d 30
```

**自动录制**（推荐）:
在 `node_params.yaml` 中设置：
```yaml
standard_robot_pp_ros2:
  ros__parameters:
    record_rosbag: true
```
系统会在比赛倒计时开始时自动录制，比赛结束时停止。

---

## 7. 调试指南

### 7.1 查看话题列表

```bash
# 列出所有活跃话题
ros2 topic list

# 查看话题详细信息
ros2 topic info /detector/armors

# 实时查看话题内容
ros2 topic echo /detector/armors

# 查看话题发布频率
ros2 topic hz /front_industrial_camera/image
```

### 7.2 查看节点列表

```bash
# 列出所有运行节点
ros2 node list

# 查看节点详细信息
ros2 node info /armor_detector_opencv
```

### 7.3 查看TF树

```bash
# 查看当前TF树结构
ros2 run tf2_tools view_frames

# 生成TF树PDF文件（frames.pdf）
evince frames.pdf  # 查看生成的PDF

# 查看特定坐标变换
ros2 run tf2_ros tf2_echo odom gimbal_pitch
```

### 7.4 动态修改参数

```bash
# 列出节点的所有参数
ros2 param list /armor_detector_opencv

# 获取参数值
ros2 param get /armor_detector_opencv detect_color

# 修改参数（实时生效）
ros2 param set /armor_detector_opencv detect_color 1

# 保存当前参数到文件
ros2 param dump /armor_detector_opencv > my_params.yaml
```

**常用参数调试**:

```bash
# 切换检测颜色（0=红，1=蓝）
ros2 param set /armor_detector_opencv detect_color 0

# 调整OpenCV二值化阈值
ros2 param set /armor_detector_opencv binary_thres 100

# 调整跟踪器最大匹配距离
ros2 param set /armor_tracker max_match_distance 0.8

# 修改弹丸初速度
ros2 param set /projectile_motion initial_speed 28.0
```

### 7.5 使用RQT工具

#### rqt_graph - 查看节点图

```bash
rqt_graph
```

显示节点和话题的连接关系，方便理解数据流。

#### rqt_image_view - 查看图像话题

```bash
ros2 run rqt_image_view rqt_image_view
```

在下拉菜单中选择要查看的图像话题。

#### rqt_plot - 绘制数值曲线

```bash
rqt_plot
```

可以绘制话题中的数值字段，如跟踪器的位置、速度等。

#### rqt_console - 查看日志

```bash
ros2 run rqt_console rqt_console
```

实时查看所有节点的日志输出，支持过滤和搜索。

### 7.6 启用调试模式

在 `node_params.yaml` 中设置 `debug: true` 启用调试输出：

```yaml
armor_detector_opencv:
  ros__parameters:
    debug: true  # 发布调试图像和标记

armor_tracker:
  ros__parameters:
    debug: true  # 发布跟踪信息和可视化

adaptive_detector:
  ros__parameters:
    debug: true  # 显示光照指标和模式切换
```

**注意**: 调试模式会增加CPU负载和延迟，实际比赛时建议关闭。

### 7.7 日志级别控制

```bash
# 以DEBUG级别启动节点
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  log_level:=debug

# 运行时修改日志级别
ros2 service call /armor_tracker/set_logger_level \
  rcl_interfaces/srv/SetLoggerLevels \
  "{levels: [{name: 'armor_tracker', level: 'DEBUG'}]}"
```

日志级别（从低到高）: `DEBUG < INFO < WARN < ERROR < FATAL`

### 7.8 常见问题诊断

#### 问题1: 检测器没有输出装甲板

**诊断步骤**:
1. 检查相机图像是否正常：`ros2 topic hz /front_industrial_camera/image`
2. 查看检测器日志：`ros2 node info /armor_detector_opencv`
3. 检查检测颜色参数：`ros2 param get /armor_detector_opencv detect_color`
4. 启用debug图像：`ros2 param set /armor_detector_opencv debug true`
5. 在RViz中查看 `/detector/debug_img` 观察检测过程

**可能原因**:
- 检测颜色设置错误
- 光照条件不佳，需要调整相机曝光/增益
- 二值化阈值不合适

#### 问题2: 跟踪器频繁丢失目标

**诊断步骤**:
1. 查看检测器输出频率：`ros2 topic hz /detector/armors`
2. 查看跟踪器状态：`ros2 topic echo /tracker/info`
3. 在RViz中观察 `/tracker/marker` 可视化

**可能原因**:
- 检测器输出不稳定
- `lost_time_thres` 设置过小
- EKF过程噪声设置不当

**解决方法**:
```bash
# 增加丢失时间阈值
ros2 param set /armor_tracker lost_time_thres 1.5

# 增加匹配距离容忍度
ros2 param set /armor_tracker max_match_distance 0.8
```

#### 问题3: 云台响应延迟大

**诊断步骤**:
1. 检查整个管道的延迟：
   ```bash
   ros2 topic echo /detector/armors | grep stamp  # 检测时间戳
   ros2 topic echo /tracker/target | grep stamp   # 跟踪时间戳
   ros2 topic echo /cmd_gimbal | grep stamp       # 指令时间戳
   ```
2. 检查节点CPU占用：`top` 或 `htop`

**可能原因**:
- 图像分辨率过高
- 检测器算法复杂度高（OpenVINO）
- CPU负载过大

**解决方法**:
- 降低相机帧率：`ros2 param set /hik_camera_ros2_driver acquisition_frame_rate 100.0`
- 使用组合节点模式：`use_composition:=True`
- 切换到OpenCV检测器（延迟更低）

#### 问题4: TF变换失败

**错误示例**:
```
[armor_tracker]: Lookup would require extrapolation into the future.
```

**诊断步骤**:
1. 检查TF树是否完整：`ros2 run tf2_tools view_frames`
2. 检查时间同步：
   ```bash
   ros2 topic echo /clock  # 如果使用sim_time
   ros2 param get /armor_tracker use_sim_time
   ```

**可能原因**:
- `use_sim_time` 参数不一致（部分节点启用，部分未启用）
- `robot_state_publisher` 未启动
- 关节状态发布频率过低

**解决方法**:
- 确保所有节点 `use_sim_time` 参数一致
- 检查 `joint_state_publisher` 是否正常运行
- 提高关节状态发布频率

---

## 8. 监视与可视化

### 8.1 RViz基本配置

启动RViz:
```bash
# 使用默认配置启动
ros2 launch pb2025_infantry_bringup bringup.launch.py use_rviz:=True

# 或单独启动RViz
rviz2
```

**推荐显示配置**:

| 显示类型 | 话题 | 说明 |
|---------|------|------|
| Image | `/detector/debug_img` | 检测器输出 |
| Image | `/opencv/detector/debug_img` | OpenCV检测器（融合模式） |
| Image | `/openvino/detector/debug_img` | OpenVINO检测器（融合模式） |
| Image | `/adaptive_detector/debug_img` | 自适应融合结果 |
| MarkerArray | `/detector/marker` | 检测装甲板可视化 |
| MarkerArray | `/tracker/marker` | 跟踪目标可视化 |
| Marker | `/aiming_marker` | 瞄准点可视化 |
| TF | （全部启用） | 坐标系显示 |
| RobotModel | `robot_description` | 机器人模型 |

**保存RViz配置**:
1. 调整好显示布局后，点击 `File` → `Save Config As...`
2. 保存为 `.rviz` 文件
3. 下次启动时加载：`rviz2 -d 你的配置.rviz`

### 8.2 自适应检测器可视化

使用专用RViz配置同时查看三个检测器输出：

```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

显示三个窗口：
1. **OpenCV Detector Output**: 传统CV方法检测结果
2. **OpenVINO Detector Output**: 深度学习方法检测结果
3. **Adaptive Detector Fusion**: 融合结果，包含：
   - 当前使用的检测器模式（绿色=OPENCV，紫色=OPENVINO，橙色=VERIFICATION）
   - 光照指标（亮度、对比度、眩光、质量分数）
   - 各检测器装甲板数量对比
   - 处理延迟

**实时调参示例**:
```bash
# 调整亮度阈值，观察模式切换
ros2 param set /adaptive_detector brightness_low_threshold 60.0
ros2 param set /adaptive_detector brightness_high_threshold 180.0

# 调整对比度阈值
ros2 param set /adaptive_detector std_threshold 25.0
```

### 8.3 使用PlotJuggler分析数据

PlotJuggler是强大的ROS数据可视化工具：

```bash
# 安装
sudo apt install ros-humble-plotjuggler-ros

# 启动
ros2 run plotjuggler plotjuggler
```

**操作步骤**:
1. 点击 `Streaming` → `ROS2 Topic Subscriber`
2. 勾选要订阅的话题（如 `/tracker/target`）
3. 点击 `OK` 开始订阅
4. 从左侧列表拖拽字段到右侧绘图区
5. 实时查看数据曲线

**推荐监控数据**:
- `/tracker/target.position.x/y/z`: 目标位置曲线
- `/tracker/target.velocity.x/y/z`: 目标速度曲线
- `/tracker/target.yaw`: 云台yaw角度曲线
- `/tracker/target.v_yaw`: 角速度曲线
- `/cmd_gimbal.position.pitch/yaw`: 云台指令曲线

**保存布局**: 点击 `File` → `Save Layout` 保存配置，下次直接加载。

### 8.4 性能监控

#### 查看CPU和内存占用

```bash
# 实时监控
htop

# 查看ROS节点资源占用
ros2 run resource_monitor resource_monitor
```

#### 查看话题带宽

```bash
# 查看所有话题的数据速率
ros2 topic bw /front_industrial_camera/image

# 输出示例：
# average: 23.45MB/s
#   mean: 0.145MB min: 0.144MB max: 0.146MB
```

#### 查看节点执行时间

在代码中添加计时：

```cpp
auto start = std::chrono::steady_clock::now();
// ... 你的代码 ...
auto end = std::chrono::steady_clock::now();
auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
RCLCPP_INFO(get_logger(), "Processing time: %ld us", elapsed);
```

或使用ROS 2性能分析工具：

```bash
# 安装
sudo apt install ros-humble-performance-test

# 运行
ros2 run performance_test perf_test --topic /detector/armors
```

### 8.5 录制和回放调试

#### 录制特定场景

```bash
# 录制5秒数据用于调试
ros2 bag record -d 5 \
  /front_industrial_camera/image \
  /detector/armors \
  /tracker/target
```

#### 慢速回放

```bash
# 以0.5倍速播放，方便观察细节
ros2 bag play your_bag.bag --rate 0.5 --clock
```

#### 逐帧播放

```bash
# 暂停播放
ros2 bag play your_bag.bag --pause --clock

# 在另一个终端逐帧推进
ros2 service call /rosbag2_player/resume std_srvs/srv/Empty
```

---

## 9. 常见问题解答

### Q1: 编译时报错 "Could not find OpenCV"

**解决方法**:
```bash
sudo apt install libopencv-dev
# 或安装完整版本
sudo apt install ros-humble-cv-bridge ros-humble-vision-opencv
```

### Q2: 运行时报错 "No such device" (串口)

**解决方法**:
1. 检查串口连接：`ls /dev/ttyACM*`
2. 配置udev规则：`./src/standard_robot_pp_ros2/script/create_udev_rules.sh`
3. 重新插拔USB
4. 检查参数文件中的 `device_name` 是否正确

### Q3: 相机启动失败

**解决方法**:
1. 检查相机是否连接：`lsusb | grep Hikvision`
2. 安装海康SDK（查看 `hik_camera_ros2_driver` 包的README）
3. 确认用户有USB设备访问权限：`sudo usermod -a -G dialout $USER`（需重新登录）

### Q4: RViz显示 "No transform from ... to ..."

**解决方法**:
1. 确保 `robot_state_publisher` 正在运行：`ros2 node list | grep robot_state`
2. 检查TF树：`ros2 run tf2_tools view_frames`
3. 在RViz的Fixed Frame中选择正确的坐标系（如 `odom` 或 `base_link`）

### Q5: 检测器检测到装甲板，但跟踪器没有输出

**解决方法**:
1. 检查 `target_frame` 参数是否正确：`ros2 param get /armor_tracker target_frame`
2. 查看TF是否可用：`ros2 run tf2_ros tf2_echo front_industrial_camera_optical_frame gimbal_pitch_odom`
3. 降低 `tracking_thres` 参数：`ros2 param set /armor_tracker tracking_thres 3`

### Q6: 云台抖动严重

**解决方法**:
1. 调大EKF过程噪声，增加平滑性：
   ```bash
   ros2 param set /armor_tracker sigma2_q_xyz 0.1
   ros2 param set /armor_tracker sigma2_q_yaw 10.0
   ```
2. 增加跟踪器匹配距离容忍度：
   ```bash
   ros2 param set /armor_tracker max_match_distance 0.8
   ```
3. 检查检测器输出稳定性，考虑切换检测器

### Q7: OpenVINO模型加载失败

**解决方法**:
1. 确认OpenVINO已正确安装：`source ~/intel/openvino_2023.3/setupvars.sh`
2. 检查模型路径宏是否展开：查看节点日志中的实际路径
3. 确认launch文件使用了 `RewrittenYaml` 处理参数文件

### Q8: 如何切换敌方颜色？

**方法1（推荐）**: 自动检测
```yaml
standard_robot_pp_ros2:
  ros__parameters:
    set_detector_color: true  # 根据裁判系统自动设置
```

**方法2**: 手动设置
```bash
# 检测红色装甲板
ros2 param set /armor_detector_opencv detect_color 0

# 检测蓝色装甲板
ros2 param set /armor_detector_opencv detect_color 1
```

### Q9: 如何提高检测帧率？

**优化建议**:
1. 降低图像分辨率（在相机参数中配置）
2. 使用OpenCV检测器（比OpenVINO快）
3. 启用组合节点模式：`use_composition:=True`
4. 关闭调试模式：`debug: false`
5. 升级硬件（CPU/内存）

### Q10: rosbag文件太大怎么办？

**解决方法**:
1. 降低相机帧率：
   ```yaml
   hik_camera_ros2_driver:
     ros__parameters:
       acquisition_frame_rate: 100.0  # 从165降到100
   ```
2. 使用压缩格式：
   ```bash
   ros2 bag record --compression-mode file --compression-format zstd ...
   ```
3. 只录制必要话题，排除图像话题
4. 启用分段录制：`max_bagfile_duration: 15`

---

## 附录A: 参数文件完整说明

主参数文件位于：`src/pb2025_infantry_bringup/params/node_params.yaml`

由于篇幅限制，这里仅列出关键参数。完整参数请直接查看该文件，文件中有详细注释。

**修改参数后无需重新编译**（因为使用了 `--symlink-install`），直接重新启动节点即可。

---

## 附录B: 自定义消息类型

本项目定义了多个自定义消息类型，位于 `src/interfaces/` 目录：

### auto_aim_interfaces

- `Armor.msg`: 单个装甲板信息
- `Armors.msg`: 装甲板数组
- `Target.msg`: 跟踪目标状态
- `TrackerInfo.msg`: 跟踪器调试信息

### pb_rm_interfaces

- `GimbalCmd.msg`: 云台控制指令
- `GameStatus.msg`: 比赛状态
- `RobotStatus.msg`: 机器人状态
- `EventData.msg`: 场地事件
- （更多裁判系统消息...）

查看消息定义：
```bash
ros2 interface show auto_aim_interfaces/msg/Target
```

---

## 附录C: 代码贡献指南

### C.1 代码风格

- **C++**: 遵循 [ROS 2 C++ Style Guide](https://docs.ros.org/en/humble/The-ROS2-Project/Contributing/Code-Style-Language-Versions.html)
- **Python**: 遵循 PEP 8
- 使用 `clang-format` 格式化C++代码
- 所有公共函数必须有注释

### C.2 提交规范

使用语义化提交信息（Semantic Commit Messages）：

```
<type>(<scope>): <subject>

[optional body]
```

**类型（type）**:
- `feat`: 新功能
- `fix`: 修复bug
- `docs`: 文档修改
- `style`: 代码格式（不影响功能）
- `refactor`: 重构
- `test`: 测试相关
- `chore`: 构建/工具相关

**示例**:
```
feat(detector): add OpenVINO detector support

- Implement ONNX model loading
- Add NMS post-processing
- Update launch file

feat(tracker): improve EKF prediction accuracy

fix(serial): resolve CRC checksum error

docs: update installation guide for OpenVINO
```

### C.3 提交Pull Request

1. Fork主仓库
2. 创建功能分支：`git checkout -b feature/your-feature-name`
3. 提交代码：`git commit -m "feat: your feature"`
4. 推送分支：`git push origin feature/your-feature-name`
5. 在GitHub上创建Pull Request

---

## 结语

本手册涵盖了pb2025步兵机器人视觉系统的完整开发流程。如有疑问，请查阅：

- **技术文档**: `CLAUDE.md` - Claude Code助手指南
- **可视化配置**: `VISUALIZATION_SETUP_COMPLETE.md` - RViz可视化配置
- **OpenVINO快速入门**: `QUICKSTART_OPENVINO.md` - OpenVINO安装和测试

**问题反馈**:
- GitHub Issues: https://github.com/SMBU-PolarBear-Robotics-Team/pb2025_infantry_ws/issues
- 团队内部讨论组

**祝你开发顺利！**

---

**文档版本**: v1.0
**最后更新**: 2025-11-17
**维护者**: SMBU PolarBear Robotics Team
