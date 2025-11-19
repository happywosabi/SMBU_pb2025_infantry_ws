#!/bin/bash
# Adaptive Detector System Diagnostic Script
# This script checks all components of the adaptive fusion system

echo "========================================="
echo "Adaptive Detector System Diagnostics"
echo "========================================="
echo ""

# Colors for output
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

check_passed=0
check_failed=0

# Function to check if a command succeeded
check_result() {
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}✓ PASS${NC}: $1"
        ((check_passed++))
    else
        echo -e "${RED}✗ FAIL${NC}: $1"
        ((check_failed++))
    fi
}

# Function to check if topic exists
check_topic() {
    ros2 topic list 2>/dev/null | grep -q "^$1$"
    check_result "Topic $1 exists"
}

# Function to check if node exists
check_node() {
    ros2 node list 2>/dev/null | grep -q "$1"
    check_result "Node $1 is running"
}

# Function to check TF frame
check_tf_frame() {
    timeout 2 ros2 run tf2_ros tf2_echo odom $1 >/dev/null 2>&1
    check_result "TF frame $1 is available"
}

echo "1. Checking ROS 2 Nodes..."
echo "-------------------------------------------"
check_node "robot_state_publisher"
check_node "joint_state_publisher"
check_node "hik_camera_ros2_driver"
check_node "armor_detector_opencv"
check_node "armor_detector_openvino"
check_node "adaptive_detector"
check_node "armor_tracker"
check_node "projectile_motion"
echo ""

echo "2. Checking TF Tree..."
echo "-------------------------------------------"
check_tf_frame "base_link"
check_tf_frame "gimbal_yaw"
check_tf_frame "gimbal_pitch"
check_tf_frame "front_industrial_camera_optical_frame"
echo ""

echo "3. Checking Topics..."
echo "-------------------------------------------"
check_topic "/tf"
check_topic "/tf_static"
check_topic "/front_industrial_camera/image"
check_topic "/front_industrial_camera/camera_info"
check_topic "/opencv/detector/armors"
check_topic "/openvino/detector/armors"
check_topic "/detector/armors"
check_topic "/tracker/target"
echo ""

echo "4. Topic Information..."
echo "-------------------------------------------"
echo "Camera image rate:"
timeout 3 ros2 topic hz /front_industrial_camera/image 2>/dev/null || echo -e "${YELLOW}Camera not publishing${NC}"
echo ""
echo "OpenCV detector rate:"
timeout 3 ros2 topic hz /opencv/detector/armors 2>/dev/null || echo -e "${YELLOW}OpenCV detector not publishing${NC}"
echo ""
echo "OpenVINO detector rate:"
timeout 3 ros2 topic hz /openvino/detector/armors 2>/dev/null || echo -e "${YELLOW}OpenVINO detector not publishing${NC}"
echo ""
echo "Fusion output rate:"
timeout 3 ros2 topic hz /detector/armors 2>/dev/null || echo -e "${YELLOW}Fusion not publishing${NC}"
echo ""

echo "========================================="
echo "Summary"
echo "========================================="
echo -e "${GREEN}Passed: $check_passed${NC}"
echo -e "${RED}Failed: $check_failed${NC}"

if [ $check_failed -eq 0 ]; then
    echo -e "${GREEN}✓ All checks passed! System is healthy.${NC}"
    exit 0
else
    echo -e "${YELLOW}⚠ Some checks failed. See details above.${NC}"
    echo ""
    echo "Common Issues:"
    echo "1. If TF frames are missing: Check robot_state_publisher is running"
    echo "2. If camera topics missing: Check camera hardware and use_hik_camera:=True"
    echo "3. If detector topics missing: Check detector nodes are running"
    echo "4. If low publish rates: Check system CPU load"
    exit 1
fi
