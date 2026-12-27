#!/usr/bin/env bash
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive

PROJECT_DIR="/workspace/COM_and_CAN_TEST"
BUILD_DIR="/tmp/com-can-test-ubuntu20-build"

apt-get update
apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    libgl1-mesa-dev \
    libqt5serialport5-dev \
    libusb-1.0-0-dev \
    make \
    qt5-qmake \
    qtbase5-dev \
    qtbase5-dev-tools

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "在 Ubuntu 20.04 中验证编译，Qt $(qmake -query QT_VERSION)..."
qmake "$PROJECT_DIR/COM_and_RJ45_TEST.pro" \
    CONFIG+=release CONFIG-=debug CONFIG-=debug_and_release
make -j"$(nproc)"

BINARY="$BUILD_DIR/COM_and_RJ45_TEST"
test -x "$BINARY"

echo "执行 Ubuntu 20.04 终端模式冒烟测试..."
printf '0\n' | "$BINARY" --tui
