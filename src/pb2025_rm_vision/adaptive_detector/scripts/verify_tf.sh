#!/bin/bash
# Quick TF Tree Verification Script

echo "========================================="
echo "TF Tree Verification"
echo "========================================="
echo ""

# Check if ROS 2 is running
if ! ros2 topic list >/dev/null 2>&1; then
    echo "❌ Error: ROS 2 not running or no nodes detected"
    echo "Please launch the system first:"
    echo "  ros2 launch adaptive_detector adaptive_fusion_launch.py use_rviz:=True"
    exit 1
fi

echo "Checking key TF transforms..."
echo ""

# Critical frame for RViz display
echo "1. Checking odom → front_industrial_camera_optical_frame:"
if timeout 2 ros2 run tf2_ros tf2_echo odom front_industrial_camera_optical_frame 2>&1 | head -5 | grep -q "Translation"; then
    echo "✅ Transform available - RViz should work!"
else
    echo "❌ Transform NOT available - This is the RViz error cause!"
    echo ""
    echo "Diagnosis:"
    echo "  - Check if robot_state_publisher is running:"
    echo "    ros2 node list | grep robot_state_publisher"
    echo "  - Check if TF topics exist:"
    echo "    ros2 topic list | grep tf"
    echo "  - View TF tree:"
    echo "    ros2 run tf2_tools view_frames"
    exit 1
fi

echo ""
echo "2. Checking intermediate frames:"
frames=("base_link" "gimbal_yaw" "gimbal_pitch")
for frame in "${frames[@]}"; do
    if timeout 1 ros2 run tf2_ros tf2_echo odom "$frame" >/dev/null 2>&1; then
        echo "  ✓ odom → $frame"
    else
        echo "  ✗ odom → $frame (MISSING)"
    fi
done

echo ""
echo "3. TF Topics Status:"
echo "/tf messages:"
timeout 2 ros2 topic hz /tf 2>/dev/null || echo "  No messages on /tf"
echo "/tf_static messages:"
timeout 2 ros2 topic hz /tf_static 2>/dev/null || echo "  No messages on /tf_static"

echo ""
echo "========================================="
echo "To view full TF tree, run:"
echo "  ros2 run tf2_tools view_frames"
echo "  evince frames.pdf"
echo "========================================="
