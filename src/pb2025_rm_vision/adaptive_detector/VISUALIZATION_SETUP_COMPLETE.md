# Adaptive Detector 可视化配置完成 ✅

## 功能说明

现在系统可以在RViz中同时显示三个检测器的输出结果：

1. **OpenCV Detector Output** - OpenCV传统CV检测器的结果
2. **OpenVINO Detector Output** - OpenVINO深度学习检测器的结果
3. **Adaptive Detector Fusion** - 融合后的最终结果，带有lighting metrics和当前模式显示

## 修改内容

### 1. 添加了debug图像绘制功能

**文件**: `src/pb2025_rm_vision/adaptive_detector/src/adaptive_detector_node.cpp`

在融合节点中添加了debug可视化，显示：
- 当前使用的检测器模式 (OPENCV/OPENVINO/VERIFICATION)
- 亮度指标 (Brightness)
- 对比度指标 (Contrast/Std)
- 眩光区域数量 (Glare Blobs)
- 图像质量分数 (Quality)
- 检测到的装甲板数量 (各检测器 + 融合结果)
- 处理延迟 (Latency)

### 2. 启用了debug模式

**修改的文件**:
- `src/pb2025_rm_vision/adaptive_detector/params/adaptive_detector.yaml`: `debug: true`
- `src/pb2025_infantry_bringup/params/node_params.yaml`:
  - `armor_detector_opencv.debug: true`
  - `armor_detector_openvino.debug_mode: true`

### 3. 创建了专用RViz配置

**文件**: `src/pb2025_rm_vision/adaptive_detector/rviz/adaptive_detector_view.rviz`

配置包含三个图像显示面板，使用Best Effort QoS策略订阅：
- `/opencv/detector/debug_img`
- `/openvino/detector/debug_img`
- `/adaptive_detector/debug_img`

### 4. 更新了launch文件

`src/pb2025_rm_vision/adaptive_detector/launch/adaptive_fusion_launch.py` 现在默认使用新的RViz配置文件。

## 使用方法

### 启动系统

```bash
# Source环境
source ~/pb2025_infantry_ws/install/setup.bash

# 启动adaptive fusion系统（会自动启动RViz）
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

### 在RViz中查看图像

RViz会自动打开并显示三个图像面板。如果没有看到图像：

1. **检查Image面板是否启用**
   - 在RViz左侧的Displays面板中
   - 确保 "OpenCV Detector Output", "OpenVINO Detector Output", 和 "Adaptive Detector Fusion" 前的复选框已勾选

2. **检查话题是否正确**
   - 点击每个Image显示，检查Topic字段
   - 应该分别是:
     - `/opencv/detector/debug_img`
     - `/openvino/detector/debug_img`
     - `/adaptive_detector/debug_img`

3. **检查相机是否发布图像**
   ```bash
   # 在新终端检查话题
   ros2 topic list | grep debug_img

   # 应该看到三个话题:
   # /adaptive_detector/debug_img
   # /opencv/detector/debug_img
   # /openvino/detector/debug_img

   # 检查话题频率
   ros2 topic hz /opencv/detector/debug_img
   ```

### 调整显示布局

在RViz中：
1. 可以通过拖拽Image面板的标题栏来重新排列窗口
2. 可以调整每个面板的大小
3. 保存布局: File → Save Config As...

### 实时调整参数

在系统运行时，可以动态调整adaptive detector的参数：

```bash
# 调整亮度阈值
ros2 param set /adaptive_detector brightness_low_threshold 60.0
ros2 param set /adaptive_detector brightness_high_threshold 180.0

# 调整对比度阈值
ros2 param set /adaptive_detector std_threshold 25.0

# 改变后可以立即在Adaptive Detector Fusion图像中看到模式切换效果
```

## 图像说明

### OpenCV Detector Output
显示传统计算机视觉检测器的结果，通常包括：
- 检测到的灯条（绿色）
- 匹配的装甲板（矩形框）
- 识别的数字

### OpenVINO Detector Output
显示深度学习检测器的结果，通常包括：
- YOLO检测框
- 置信度分数
- 识别的装甲板类型

### Adaptive Detector Fusion
显示融合后的结果和诊断信息：
- **顶部黄色**: 标题 "Adaptive Detector - Fusion Result"
- **第二行彩色**: 当前模式
  - 绿色 "Mode: OPENCV" - 使用OpenCV检测器
  - 紫色 "Mode: OPENVINO" - 使用OpenVINO检测器
  - 橙色 "Mode: VERIFICATION" - 验证模式（两个都用）
- **白色文字**: Lighting metrics
  - Brightness: 平均亮度 (0-255)
  - Contrast(Std): 对比度标准差
  - Glare Blobs: 眩光区域数量
  - Quality: 综合质量分数 (0-1)
  - Armors: 各检测器和融合结果的装甲板数量
  - Latency: 融合处理延迟（微秒）

## 性能影响

启用debug图像会增加计算开销：
- OpenCV debug: ~1-2ms
- OpenVINO debug: ~1-2ms
- Adaptive debug绘制: ~0.5ms
- 总增加延迟: ~3-5ms

如果需要最大性能，可以在node_params.yaml中禁用debug模式。

## 无相机测试

如果没有连接相机，可以使用rosbag测试：

```bash
# 终端1: 播放rosbag
ros2 bag play your_rosbag.bag --clock

# 终端2: 启动系统（禁用相机，启用sim_time）
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_sim_time:=True
```

## 故障排查

### 问题1: RViz显示空白
**检查**:
```bash
ros2 topic echo /opencv/detector/debug_img --once
```
如果没有输出，检查相机是否正常工作。

### 问题2: 只显示部分图像
**原因**: 某个检测器可能没有启动或崩溃

**解决**:
```bash
# 检查所有节点是否运行
ros2 node list | grep detector

# 应该看到:
# /armor_detector_opencv
# /armor_detector_openvino
# /adaptive_detector
```

### 问题3: 图像显示但没有标注
**原因**: debug模式可能没有启用

**解决**: 确认参数文件中debug参数为true，重新启动系统

### 问题4: RViz性能差/卡顿
**解决**:
1. 降低相机帧率 (在node_params.yaml中修改 `acquisition_frame_rate`)
2. 关闭不需要的RViz显示面板
3. 在Image面板设置中降低"Image Rendering"质量

## 参数调优建议

根据实际环境调整adaptive detector的参数，观察融合结果的变化：

**室内明亮环境**:
```bash
ros2 param set /adaptive_detector brightness_low_threshold 80.0
ros2 param set /adaptive_detector brightness_high_threshold 220.0
```

**室外或多变光照**:
```bash
ros2 param set /adaptive_detector brightness_low_threshold 40.0
ros2 param set /adaptive_detector brightness_high_threshold 180.0
```

**夜间或低光照**:
```bash
ros2 param set /adaptive_detector brightness_low_threshold 30.0
ros2 param set /adaptive_detector brightness_high_threshold 150.0
```

观察Adaptive Detector Fusion图像中的"Mode"指示，确认系统是否根据lighting metrics正确切换检测器。

## 下一步

现在你可以：
1. 观察三个检测器在不同光照条件下的表现
2. 实时调整参数，优化fusion策略
3. 记录rosbag用于离线分析和调优
4. 在README.md中记录最佳参数配置

---

**配置完成日期**: 2025-11-17
**状态**: 可用于实际测试和参数调优
**Copyright**: 2025 SMBU PolarBear Robotics Team
