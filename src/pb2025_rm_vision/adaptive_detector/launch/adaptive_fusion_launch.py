# Copyright 2025 SMBU PolarBear Robotics Team
# Licensed under the MIT License

"""
Adaptive Fusion Vision Launch File

This launch file starts the full adaptive fusion detection system:
1. Camera driver (optional)
2. OpenCV detector (remapped to /opencv/detector/armors)
3. OpenVINO detector (remapped to /openvino/detector/armors)
4. Adaptive detector fusion node
5. Tracker
6. Projectile motion compensation
7. RViz2 visualization (optional)

The adaptive detector subscribes to both detector outputs and intelligently
selects the best result based on lighting conditions.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.actions import Node
from launch_ros.descriptions import ParameterFile
from nav2_common.launch import RewrittenYaml


def generate_launch_description():
    # Get package directories
    bringup_dir = get_package_share_directory("pb2025_infantry_bringup")
    adaptive_detector_dir = get_package_share_directory("adaptive_detector")
    vision_bringup_dir = get_package_share_directory("pb2025_vision_bringup")
    robot_description_dir = get_package_share_directory("pb2025_robot_description")

    # Declare launch arguments
    declare_params_file_cmd = DeclareLaunchArgument(
        "params_file",
        default_value=os.path.join(bringup_dir, "params", "node_params.yaml"),
        description="Full path to the main ROS2 parameters file",
    )

    declare_adaptive_params_file_cmd = DeclareLaunchArgument(
        "adaptive_params_file",
        default_value=os.path.join(adaptive_detector_dir, "params", "adaptive_detector.yaml"),
        description="Full path to adaptive detector parameters file",
    )

    declare_use_sim_time_cmd = DeclareLaunchArgument(
        "use_sim_time",
        default_value="false",
        description="Use simulation clock if true",
    )

    declare_use_hik_camera_cmd = DeclareLaunchArgument(
        "use_hik_camera",
        default_value="True",
        description="Whether to launch camera driver",
    )

    declare_use_respawn_cmd = DeclareLaunchArgument(
        "use_respawn",
        default_value="False",
        description="Whether to respawn if a node crashes",
    )

    declare_log_level_cmd = DeclareLaunchArgument(
        "log_level",
        default_value="info",
        description="Log level",
    )

    declare_use_rviz_cmd = DeclareLaunchArgument(
        "use_rviz",
        default_value="False",
        description="Whether to start RViz",
    )

    declare_rviz_config_file_cmd = DeclareLaunchArgument(
        "rviz_config_file",
        default_value=os.path.join(adaptive_detector_dir, "rviz", "adaptive_detector_view.rviz"),
        description="Full path to the RViz config file to use",
    )

    declare_use_robot_state_pub_cmd = DeclareLaunchArgument(
        "use_robot_state_pub",
        default_value="True",
        description="Whether to start the robot state publisher",
    )

    declare_robot_name_cmd = DeclareLaunchArgument(
        "robot_name",
        default_value="pb2025_infantry_robot",
        description="The file name of the robot xmacro to be used",
    )

    # Get launch configurations
    params_file = LaunchConfiguration("params_file")
    adaptive_params_file = LaunchConfiguration("adaptive_params_file")
    use_sim_time = LaunchConfiguration("use_sim_time")
    use_hik_camera = LaunchConfiguration("use_hik_camera")
    use_respawn = LaunchConfiguration("use_respawn")
    log_level = LaunchConfiguration("log_level")
    use_rviz = LaunchConfiguration("use_rviz")
    rviz_config_file = LaunchConfiguration("rviz_config_file")
    use_robot_state_pub = LaunchConfiguration("use_robot_state_pub")
    robot_name = LaunchConfiguration("robot_name")

    # Process parameter files with macro substitution (e.g., $(find-pkg-share))
    param_substitutions = {"use_sim_time": use_sim_time}

    configured_params = ParameterFile(
        RewrittenYaml(
            source_file=params_file,
            root_key="",  # Empty string for root namespace
            param_rewrites=param_substitutions,
            convert_types=True,
        ),
        allow_substs=True,
    )

    configured_adaptive_params = ParameterFile(
        RewrittenYaml(
            source_file=adaptive_params_file,
            root_key="",
            param_rewrites=param_substitutions,
            convert_types=True,
        ),
        allow_substs=True,
    )

    # Camera node (optional)
    camera_node = Node(
        condition=IfCondition(use_hik_camera),
        package="hik_camera_ros2_driver",
        executable="hik_camera_ros2_driver_node",
        name="hik_camera_ros2_driver",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
    )

    # OpenCV detector with topic remapping to /opencv namespace
    opencv_detector_node = Node(
        package="armor_detector_opencv",
        executable="armor_detector_opencv_node",
        name="armor_detector_opencv",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
        remappings=[
            ("/detector/armors", "/opencv/detector/armors"),
            ("/detector/marker", "/opencv/detector/marker"),
            ("/detector/debug_lights", "/opencv/detector/debug_lights"),
            ("/detector/debug_armors", "/opencv/detector/debug_armors"),
            ("/detector/binary_img", "/opencv/detector/binary_img"),
            ("/detector/number_img", "/opencv/detector/number_img"),
            ("/detector/debug_img", "/opencv/detector/debug_img"),
        ],
    )

    # OpenVINO detector with topic remapping to /openvino namespace
    openvino_detector_node = Node(
        package="armor_detector_openvino",
        executable="armor_detector_openvino_node",
        name="armor_detector_openvino",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
        remappings=[
            ("/detector/armors", "/openvino/detector/armors"),
            ("/detector/marker", "/openvino/detector/marker"),
            ("/detector/debug_img", "/openvino/detector/debug_img"),
        ],
    )

    # Adaptive detector fusion node
    adaptive_detector_node = Node(
        package="adaptive_detector",
        executable="adaptive_detector_node",
        name="adaptive_detector",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_adaptive_params],
        arguments=["--ros-args", "--log-level", log_level],
        remappings=[
            # Subscribe to camera image to evaluate lighting
            ("/detector/image", "/front_industrial_camera/image"),
        ],
    )

    # Tracker node
    tracker_node = Node(
        package="armor_tracker",
        executable="armor_tracker_node",
        name="armor_tracker",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
    )

    # Projectile motion node
    projectile_motion_node = Node(
        package="projectile_motion",
        executable="projectile_motion_node",
        name="projectile_motion",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
    )

    # RViz node via IncludeLaunchDescription
    # Note: There's a known issue with IfCondition not working correctly for RViz in this context.
    # RViz will always start when this launch file is run. Close the window if not needed.
    start_rviz_cmd = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            os.path.join(vision_bringup_dir, "launch", "rviz_launch.py")
        ),
        launch_arguments={
            "namespace": "",
            "use_sim_time": use_sim_time,
            "rviz_config": rviz_config_file,
        }.items(),
    )

    # Robot state publisher (publishes TF tree from URDF)
    robot_state_pub_cmd = IncludeLaunchDescription(
        PythonLaunchDescriptionSource(
            os.path.join(robot_description_dir, "launch", "robot_description_launch.py")
        ),
        condition=IfCondition(use_robot_state_pub),
        launch_arguments={
            "namespace": "",
            "use_sim_time": use_sim_time,
            "robot_name": robot_name,
            "use_rviz": "False",
        }.items(),
    )

    # Joint state publisher (aggregates joint states for TF tree)
    joint_state_pub_node = Node(
        condition=IfCondition(use_robot_state_pub),
        package="joint_state_publisher",
        executable="joint_state_publisher",
        name="joint_state_publisher",
        output="screen",
        respawn=use_respawn,
        respawn_delay=2.0,
        parameters=[configured_params],
        arguments=["--ros-args", "--log-level", log_level],
    )

    # Create the launch description
    ld = LaunchDescription()

    # Declare launch arguments
    ld.add_action(declare_params_file_cmd)
    ld.add_action(declare_adaptive_params_file_cmd)
    ld.add_action(declare_use_sim_time_cmd)
    ld.add_action(declare_use_hik_camera_cmd)
    ld.add_action(declare_use_respawn_cmd)
    ld.add_action(declare_log_level_cmd)
    ld.add_action(declare_use_rviz_cmd)
    ld.add_action(declare_rviz_config_file_cmd)
    ld.add_action(declare_use_robot_state_pub_cmd)
    ld.add_action(declare_robot_name_cmd)

    # Add nodes in order (robot_state_pub MUST be first for TF tree)
    ld.add_action(robot_state_pub_cmd)
    ld.add_action(joint_state_pub_node)
    ld.add_action(camera_node)
    ld.add_action(opencv_detector_node)
    ld.add_action(openvino_detector_node)
    ld.add_action(adaptive_detector_node)
    ld.add_action(tracker_node)
    ld.add_action(projectile_motion_node)
    ld.add_action(start_rviz_cmd)

    return ld
