#!/bin/bash
# Quick test script for OpenVINO model path fix

echo "========================================"
echo "OpenVINO Model Path Fix - Quick Test"
echo "========================================"
echo ""

# Colors
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo "This script will test if the OpenVINO detector can load the model correctly."
echo ""

# Check if sourced
if [ -z "$ROS_DISTRO" ]; then
    echo -e "${RED}❌ ROS 2 environment not sourced!${NC}"
    echo "Please run: source ~/pb2025_infantry_ws/install/setup.bash"
    exit 1
fi

echo -e "${GREEN}✓${NC} ROS 2 environment sourced (ROS_DISTRO=$ROS_DISTRO)"
echo ""

# Check if packages exist
echo "Checking packages..."
ros2 pkg prefix armor_detector_openvino >/dev/null 2>&1
if [ $? -eq 0 ]; then
    echo -e "${GREEN}✓${NC} armor_detector_openvino package found"
else
    echo -e "${RED}✗${NC} armor_detector_openvino package NOT found"
    echo "Please build the workspace first"
    exit 1
fi

ros2 pkg prefix adaptive_detector >/dev/null 2>&1
if [ $? -eq 0 ]; then
    echo -e "${GREEN}✓${NC} adaptive_detector package found"
else
    echo -e "${RED}✗${NC} adaptive_detector package NOT found"
    echo "Please build the workspace first"
    exit 1
fi

echo ""

# Check if model file exists
MODEL_DIR=$(ros2 pkg prefix armor_detector_openvino 2>/dev/null)/share/armor_detector_openvino/model
MODEL_FILE="$MODEL_DIR/opt-1208-001.onnx"

echo "Checking model file..."
if [ -f "$MODEL_FILE" ]; then
    FILE_SIZE=$(du -h "$MODEL_FILE" | cut -f1)
    echo -e "${GREEN}✓${NC} Model file found: $MODEL_FILE ($FILE_SIZE)"
else
    echo -e "${RED}✗${NC} Model file NOT found at: $MODEL_FILE"
    echo "Please check if git-lfs is installed and model was downloaded"
    exit 1
fi

echo ""
echo "========================================"
echo "All checks passed! Ready to launch."
echo "========================================"
echo ""
echo "To launch the system with RViz:"
echo -e "${YELLOW}ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True${NC}"
echo ""
echo "To check if OpenVINO detector initialized successfully, look for:"
echo -e "${GREEN}[openvino.armor_detector_openvino] Initializing armor_detector_openvino...${NC}"
echo ""
echo "You should NOT see:"
echo -e "${RED}[ERROR] Require model_path but got empty${NC}"
echo ""
echo "To verify topics are publishing:"
echo -e "${YELLOW}ros2 topic list | grep armors${NC}"
echo ""
