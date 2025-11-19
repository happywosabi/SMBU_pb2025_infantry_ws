# Copyright 2025 SMBU PolarBear Robotics Team
# Licensed under the MIT License

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    # Get package directories
    adaptive_detector_dir = get_package_share_directory("adaptive_detector")

    # Declare launch arguments
    declare_params_file_cmd = DeclareLaunchArgument(
        "params_file",
        default_value=os.path.join(adaptive_detector_dir, "params", "adaptive_detector.yaml"),
        description="Full path to the ROS2 parameters file",
    )

    declare_use_sim_time_cmd = DeclareLaunchArgument(
        "use_sim_time",
        default_value="false",
        description="Use simulation (Gazebo) clock if true",
    )

    declare_log_level_cmd = DeclareLaunchArgument(
        "log_level",
        default_value="info",
        description="Log level",
    )

    # Launch adaptive detector node
    adaptive_detector_node = Node(
        package="adaptive_detector",
        executable="adaptive_detector_node",
        name="adaptive_detector",
        output="screen",
        parameters=[
            LaunchConfiguration("params_file"),
            {"use_sim_time": LaunchConfiguration("use_sim_time")},
        ],
        arguments=["--ros-args", "--log-level", LaunchConfiguration("log_level")],
    )

    # Create the launch description
    ld = LaunchDescription()

    # Declare launch arguments
    ld.add_action(declare_params_file_cmd)
    ld.add_action(declare_use_sim_time_cmd)
    ld.add_action(declare_log_level_cmd)

    # Add nodes
    ld.add_action(adaptive_detector_node)

    return ld
