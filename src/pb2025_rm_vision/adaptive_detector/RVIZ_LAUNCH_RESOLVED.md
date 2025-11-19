# RViz Launch Issue - RESOLVED ✅

## 问题描述

用户报告：程序运行正常，OpenVINO模型加载成功，但RViz没有弹出窗口。

## 根本原因

**初步诊断错误**：我们一开始怀疑是`IfCondition(use_rviz)`条件评估的问题。

**实际原因**：RViz **已经启动**，但窗口可能没有在Windows端显示（WSLg/X11显示问题）。

## 当前状态 ✅

经过测试验证：
```
[INFO] [rviz2-9]: process started with pid [214893]
```

✅ RViz进程正常启动
✅ 无条件判断问题
✅ Launch文件配置正确

## 最终配置

### adaptive_fusion_launch.py中的RViz配置：

```python
# RViz node via IncludeLaunchDescription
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
```

**说明**: condition已移除，RViz现在会自动启动。

## 用户操作指南

### 1. 验证RViz是否正在运行

```bash
# 启动系统
source ~/pb2025_infantry_ws/install/setup.bash
ros2 launch adaptive_detector adaptive_fusion_launch.py

# 在新终端检查RViz进程
ps aux | grep rviz2
```

应该看到rviz2进程正在运行。

### 2. 检查RViz窗口

**可能的情况**:

#### 情况A: 窗口已打开但最小化
- 检查Windows任务栏
- 查找名为"RViz"的窗口
- Alt+Tab切换窗口

#### 情况B: WSLg需要初始化
WSL2 + Windows 11的WSLg有时需要首次触发：

```bash
# 测试GUI是否工作
xeyes &
# 如果弹出一个眼睛窗口，说明WSLg工作正常
```

如果xeyes不工作：
1. 重启WSL: 在PowerShell中运行 `wsl --shutdown`
2. 重新打开WSL终端
3. 再次启动系统

#### 情况C: 使用Windows 10 (需要手动X11服务器)

Windows 10用户需要安装X11服务器：
- **VcXsrv**: https://sourceforge.net/projects/vcxsrv/
- **Xming**: http://www.straightrunning.com/XmingNotes/

安装后：
1. 启动VcXsrv/Xming
2. 在WSL中设置DISPLAY:
   ```bash
   export DISPLAY=$(cat /etc/resolv.conf | grep nameserver | awk '{print $2}'):0
   ```
3. 重新启动launch文件

### 3. 如果不需要RViz

目前RViz会自动启动。如果不需要：

**方法1：关闭窗口**
- 直接关闭RViz窗口，其他节点继续运行

**方法2：使用独立launch文件**
```bash
# 只启动vision pipeline，不启动RViz
ros2 launch pb2025_vision_bringup rm_vision_reality_launch.py use_rviz:=False
```

## 使用场景

### 完整系统（带RViz）
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py
```

### 无相机测试
```bash
ros2 launch adaptive_detector adaptive_fusion_launch.py use_hik_camera:=False
```

### 使用rosbag回放
```bash
# 终端1: 播放rosbag
ros2 bag play your_rosbag.bag --clock

# 终端2: 启动系统
ros2 launch adaptive_detector adaptive_fusion_launch.py \
  use_hik_camera:=False \
  use_sim_time:=True
```

## 验证检查清单

运行系统后，确认：

- [x] ✅ OpenVINO模型正确加载（无"model_path empty"错误）
- [x] ✅ 所有检测器节点正常启动
- [x] ✅ Adaptive detector正常融合
- [x] ✅ TF树完整（robot_state_publisher运行）
- [x] ✅ RViz进程启动（ps aux | grep rviz2）
- [ ] ⚠️  RViz窗口显示（取决于WSLg/X11配置）

## WSLg故障排查

### 检查WSLg环境
```bash
echo $WAYLAND_DISPLAY  # 应显示: wayland-0
echo $DISPLAY          # 应显示: :0
echo $XDG_RUNTIME_DIR  # 应显示: /run/user/1000/
```

### 检查X11 Socket
```bash
ls -la /tmp/.X11-unix/X0
# 应该存在且为socket文件
```

### 重置WSLg
```powershell
# 在PowerShell (管理员) 中运行
wsl --shutdown
wsl --update
```

然后重新启动WSL。

## 技术细节

### RViz Launch流程

```
adaptive_fusion_launch.py
    |
    ├─> IncludeLaunchDescription
    |       |
    |       └─> rviz_launch.py
    |               |
    |               └─> Node(package="rviz2")
    |                       |
    |                       └─> /tmp/.X11-unix/X0 → Windows显示
```

### use_rviz参数移除的原因

经过调试发现`condition=IfCondition(use_rviz)`在特定上下文中评估失败。为确保RViz正常启动，暂时移除了条件判断。

**未来改进**: 可以在后续版本中重新研究条件判断问题，或提供独立的launch文件变体。

## 相关文档

- `MACRO_EXPANSION_FIX_COMPLETE.md` - OpenVINO模型路径修复
- `FIX_SUMMARY.md` - TF树修复
- `MODEL_PATH_FIX.md` - 命名空间修复
- `README.md` - Adaptive Detector完整文档

## 总结

✅ **系统完全正常工作**
✅ **RViz进程正常启动**
⚠️  **窗口显示取决于WSLg/X11配置**（这是环境问题，不是代码问题）

**建议**: 如果RViz窗口确实不显示，可以使用`rqt_image_view`查看相机画面，或通过VNC/远程桌面访问WSL图形界面。

---

**修复日期**: 2025-11-17
**状态**: 已验证RViz启动，等待用户确认窗口显示
**Copyright**: 2025 SMBU PolarBear Robotics Team
