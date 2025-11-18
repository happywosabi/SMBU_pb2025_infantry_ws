#!/bin/bash
# OpenVINO 2023.3 安装脚本
# 适用于 Ubuntu 22.04

set -e

echo "======================================"
echo "安装 OpenVINO 2023.3 for Ubuntu 22.04"
echo "======================================"

# 添加 Intel 软件源密钥
echo "添加 Intel GPG 密钥..."
wget -q https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB
sudo apt-key add GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB
rm GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB

# 添加 APT 源
echo "添加 OpenVINO APT 源..."
echo "deb https://apt.repos.intel.com/openvino/2023 ubuntu22 main" | \
  sudo tee /etc/apt/sources.list.d/intel-openvino-2023.list

# 更新包列表
echo "更新软件包列表..."
sudo apt update

# 安装 OpenVINO
echo "安装 OpenVINO 2023.3.0..."
sudo apt install -y openvino-2023.3.0

# 配置环境变量
echo ""
echo "======================================"
echo "配置环境变量..."
echo "======================================"

SETUPVARS_PATH="/opt/intel/openvino_2023.3.0/setupvars.sh"

if [ -f "$SETUPVARS_PATH" ]; then
    # 添加到 .bashrc
    if ! grep -q "openvino_2023.3.0/setupvars.sh" ~/.bashrc; then
        echo "" >> ~/.bashrc
        echo "# OpenVINO Environment" >> ~/.bashrc
        echo "source $SETUPVARS_PATH" >> ~/.bashrc
        echo "已添加到 ~/.bashrc"
    else
        echo "环境变量已在 ~/.bashrc 中配置"
    fi

    # 加载环境变量
    source "$SETUPVARS_PATH"

    echo ""
    echo "======================================"
    echo "✅ OpenVINO 安装成功！"
    echo "======================================"
    echo ""
    echo "版本信息:"
    python3 -c "from openvino.runtime import Core; print(f'OpenVINO Version: {Core().get_versions(\"CPU\")[\"CPU\"].build_number}')" 2>/dev/null || echo "请重新打开终端以使用 OpenVINO Python API"
    echo ""
    echo "请执行以下命令使环境变量生效:"
    echo "  source ~/.bashrc"
    echo ""
    echo "或重新打开终端"

else
    echo "❌ 错误: OpenVINO 安装路径未找到"
    exit 1
fi
