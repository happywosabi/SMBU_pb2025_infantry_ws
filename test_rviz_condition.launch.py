#!/usr/bin/env python3
"""Minimal test launch file to debug RViz condition"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    # Declare argument
    declare_use_rviz_cmd = DeclareLaunchArgument(
        "use_rviz",
        default_value="False",
        description="Whether to start RViz",
    )

    # Get configuration
    use_rviz = LaunchConfiguration("use_rviz")

    # Create RViz node with condition
    rviz_node = Node(
        condition=IfCondition(use_rviz),
        package="rviz2",
        executable="rviz2",
        name="rviz2_test",
        output="screen",
    )

    # Create launch description
    ld = LaunchDescription()
    ld.add_action(declare_use_rviz_cmd)
    ld.add_action(rviz_node)

    return ld
