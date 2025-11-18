#!/bin/bash
# 快速测试脚本 - 验证 OpenVINO 检测器

echo "=========================================="
echo "OpenVINO 检测器环境验证"
echo "=========================================="
echo ""

# 加载环境
echo "1. 加载 ROS 2 环境..."
source /home/happywosabi/pb2025_infantry_ws/install/setup.bash

# 检查包是否存在
echo "2. 检查 armor_detector_openvino 包..."
if ros2 pkg list | grep -q "armor_detector_openvino"; then
    echo "   ✅ armor_detector_openvino 包找到了！"
else
    echo "   ❌ 错误：找不到 armor_detector_openvino 包"
    echo "   请先编译：colcon build --packages-select armor_detector_openvino"
    exit 1
fi

# 检查 OpenVINO Python
echo "3. 检查 OpenVINO Python API..."
python3 -c "from openvino.runtime import Core; print('   ✅ OpenVINO 版本:', Core().get_versions('CPU')['CPU'].build_number)" 2>/dev/null || echo "   ❌ OpenVINO Python API 不可用"

# 检查模型文件
echo "4. 检查模型文件..."
MODEL_DIR="/home/happywosabi/pb2025_infantry_ws/install/armor_detector_openvino/share/armor_detector_openvino/model"
if [ -f "$MODEL_DIR/opt-1208-001.onnx" ]; then
    echo "   ✅ 主模型: opt-1208-001.onnx ($(du -h $MODEL_DIR/opt-1208-001.onnx | cut -f1))"
else
    echo "   ❌ 主模型文件缺失"
fi
if [ -f "$MODEL_DIR/mlp.onnx" ]; then
    echo "   ✅ 分类器: mlp.onnx ($(du -h $MODEL_DIR/mlp.onnx | cut -f1))"
else
    echo "   ❌ 分类器文件缺失"
fi

echo ""
echo "=========================================="
echo "验证完成！"
echo "=========================================="
echo ""
echo "启动命令："
echo "  ros2 launch pb2025_infantry_bringup bringup.launch.py detector:=openvino"
echo ""
echo "注意：每次打开新终端都需要执行："
echo "  source ~/pb2025_infantry_ws/install/setup.bash"
echo ""
