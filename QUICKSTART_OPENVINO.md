# OpenVINO 光照自适应混合检测系统 - 快速开始指南

## 📋 当前进度

✅ **已完成的配置**：
1. OpenVINO 检测器包已启用（删除了 COLCON_IGNORE）
2. 参数文件已配置（node_params.yaml）
3. 模型文件已就位（opt-1208-001.onnx + mlp.onnx）

⏳ **需要您完成的步骤**：
1. 安装 OpenVINO 2023.3
2. 编译系统
3. 测试运行

---

## 🚀 第一步：安装 OpenVINO 2023.3

### 方法 A：使用提供的脚本（推荐）

```bash
cd ~/pb2025_infantry_ws
./install_openvino.sh
```

脚本执行完成后，**重新打开终端**或执行：
```bash
source ~/.bashrc
```

### 方法 B：手动安装

```bash
# 1. 添加 Intel GPG 密钥
wget https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB
sudo apt-key add GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB

# 2. 添加 APT 源
echo "deb https://apt.repos.intel.com/openvino/2023 ubuntu22 main" | \
  sudo tee /etc/apt/sources.list.d/intel-openvino-2023.list

# 3. 安装
sudo apt update
sudo apt install openvino-2023.3.0

# 4. 配置环境变量（添加到 ~/.bashrc）
echo "source /opt/intel/openvino_2023.3.0/setupvars.sh" >> ~/.bashrc
source ~/.bashrc
```

### 验证安装

```bash
# 检查 OpenVINO 版本
python3 -c "from openvino.runtime import Core; print(Core().get_versions('CPU'))"

# 应该看到类似输出：
# {'CPU': <Version: 2023.3.0...>}
```

---

## 🔧 第二步：编译系统

### 编译 OpenVINO 检测器

```bash
cd ~/pb2025_infantry_ws

# 确保环境变量已加载
source /opt/intel/openvino_2023.3.0/setupvars.sh
source install/setup.bash

# 编译 OpenVINO 检测器包
colcon build --symlink-install \
  --packages-select armor_detector_openvino \
  --cmake-args -DCMAKE_BUILD_TYPE=Release

# 如果编译成功，重新加载环境
source install/setup.bash
```

### 预期输出

```
Starting >>> armor_detector_openvino
Finished <<< armor_detector_openvino [XX.Xs]

Summary: 1 package finished [XX.Xs]
```

### 常见编译错误处理

**错误 1**: `Could not find a package configuration file provided by "OpenVINO"`
- **原因**: OpenVINO 未安装或环境变量未加载
- **解决**: 确认执行了 `source /opt/intel/openvino_2023.3.0/setupvars.sh`

**错误 2**: `undefined reference to openvino::*`
- **原因**: OpenVINO 库链接问题
- **解决**: 清理并重新编译 `rm -rf build/armor_detector_openvino install/armor_detector_openvino`

---

## 🧪 第三步：测试 OpenVINO 检测器

### 测试 1: 单独运行 OpenVINO 检测器

```bash
# 启动 OpenVINO 检测器（不带 RViz）
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=openvino \
  use_rviz:=False
```

### 预期输出

```
[INFO] [armor_detector_openvino]: Initializing armor_detector_openvino
[INFO] [armor_detector_openvino]: OpenVINO model loaded successfully
[INFO] [armor_detector_openvino]: Device: CPU
[INFO] [hik_camera_ros2_driver]: Publishing image!
```

**检查话题**：
```bash
# 在另一个终端
ros2 topic list | grep detector
# 应该看到:
# /detector/armors
# /detector/marker (debug可视化)

# 查看检测结果
ros2 topic echo /detector/armors --once
```

### 测试 2: 与 OpenCV 检测器对比

**OpenCV 检测器**：
```bash
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=opencv \
  use_rviz:=False
```

**OpenVINO 检测器**：
```bash
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=openvino \
  use_rviz:=False
```

### 测试 3: 使用 rosbag 测试

```bash
# 播放 rosbag（需要提前录制）
ros2 bag play your_rosbag.bag --clock

# 在另一个终端启动检测系统
ros2 launch pb2025_infantry_bringup bringup.launch.py \
  detector:=openvino \
  use_sim_time:=True \
  use_hik_camera:=False \
  use_robot_state_pub:=True \
  use_rviz:=True
```

---

## 📊 性能基准测试

### 测试延迟

```bash
# 在检测器运行时，另一个终端执行
ros2 topic hz /detector/armors
ros2 topic delay /detector/armors
```

**预期指标**：
- **帧率**: 60-80 Hz
- **延迟**: 8-15 ms（取决于 NUC 性能）

### 测试检测质量

录制包含不同光照场景的 rosbag，对比两个检测器：

| 场景 | OpenCV | OpenVINO | 备注 |
|------|--------|----------|------|
| 正常光照 | ⭐⭐⭐⭐⭐ | ⭐⭐⭐⭐ | OpenCV更精准 |
| 暗光环境 | ⭐⭐ | ⭐⭐⭐⭐⭐ | OpenVINO更鲁棒 |
| 强光/逆光 | ⭐⭐ | ⭐⭐⭐⭐ | OpenVINO更稳定 |
| 混合光照 | ⭐⭐⭐ | ⭐⭐⭐⭐⭐ | OpenVINO明显优势 |

---

## ⚙️ 性能优化建议

### Intel NUC 优化配置

在 `node_params.yaml` 中调整：

```yaml
armor_detector_openvino:
  detector:
    device_type: "CPU"
    # Intel 优化选项（如果支持）
    performance_hint: "LATENCY"  # 低延迟优先
    # 或
    performance_hint: "THROUGHPUT"  # 高吞吐优先
```

### 降低延迟的方法

1. **降低图像分辨率**（如果相机支持）
2. **降低帧率**：`acquisition_frame_rate: 120.0`（从165降到120）
3. **启用 CPU 绑核**（高级）：
   ```bash
   # 绑定到特定CPU核心
   taskset -c 0-3 ros2 launch ...
   ```

---

## 🐛 故障排除

### 问题 1: 检测器启动失败

**错误**: `Failed to load OpenVINO model`

**检查清单**:
- [ ] OpenVINO 环境变量已加载：`echo $INTEL_OPENVINO_DIR`
- [ ] 模型文件存在：`ls src/pb2025_rm_vision/armor_detector_openvino/model/`
- [ ] 包已正确编译：`ls install/armor_detector_openvino/`

### 问题 2: 检测延迟过高

**症状**: 帧率 < 30 Hz

**可能原因**:
1. NUC 性能不足 → 降低相机帧率
2. CPU 占用过高 → 关闭其他进程
3. 内存不足 → 检查 `top` 或 `htop`

**解决方案**:
```bash
# 降低相机帧率
ros2 param set /hik_camera_ros2_driver acquisition_frame_rate 100.0

# 降低OpenVINO置信度阈值（减少后处理）
ros2 param set /armor_detector_openvino confidence_threshold 0.3
```

### 问题 3: 无检测输出

**检查**:
```bash
# 1. 相机是否发布图像
ros2 topic hz /front_industrial_camera/image

# 2. 检测器是否订阅
ros2 node info /armor_detector_openvino

# 3. 检查参数
ros2 param list /armor_detector_openvino
ros2 param get /armor_detector_openvino camera_name
```

---

## 📈 下一步：融合系统开发

完成 OpenVINO 检测器测试后，下一阶段将开发：

1. **光照评估模块** (`lighting_evaluator`)
2. **自适应控制器** (`adaptive_controller`)
3. **检测融合节点** (`detector_fusion`)

预计开发周期：**4-5周**

---

## 📞 支持

如果遇到问题，请提供以下信息：

1. **错误日志**：完整的终端输出
2. **系统信息**：
   ```bash
   uname -a
   cat /proc/cpuinfo | grep "model name" | head -1
   free -h
   ```
3. **OpenVINO 版本**：
   ```bash
   python3 -c "from openvino.runtime import Core; print(Core().get_versions('CPU'))"
   ```
4. **ROS 2 环境**：
   ```bash
   printenv | grep ROS
   ```

---

**最后更新**: 2025-11-16
**作者**: Claude Code Assistant
