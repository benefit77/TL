#!/usr/bin/env bash
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive

PROJECT_DIR="/workspace/COM_and_CAN_TEST"
BUILD_DIR="/tmp/com-can-test-ubuntu20-build"
OUTPUT_DIR="/workspace/dist/ubuntu20.04"
OUTPUT_NAME="COM_and_RJ45_TEST-ubuntu20.04-x86_64.AppImage"

apt-get update
apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    curl \
    file \
    libgl1-mesa-dev \
    libqt5serialport5-dev \
    libusb-1.0-0-dev \
    make \
    patchelf \
    qt5-qmake \
    qtbase5-dev \
    qtbase5-dev-tools \
    xz-utils

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

echo "在 Ubuntu 20.04 中编译 Qt $(qmake -query QT_VERSION)..."
qmake "$PROJECT_DIR/COM_and_RJ45_TEST.pro" \
    CONFIG+=release CONFIG-=debug CONFIG-=debug_and_release
make -j"$(nproc)"

BINARY="$BUILD_DIR/COM_and_RJ45_TEST"
test -x "$BINARY"

echo "执行 Ubuntu 20.04 终端模式冒烟测试..."
printf '0\n' | "$BINARY" --tui

export APP_BINARY="$BINARY"
export APPIMAGE_OUTPUT_DIR="$OUTPUT_DIR"
export APPIMAGE_OUTPUT_NAME="$OUTPUT_NAME"
export APPIMAGE_WORK_DIR="/tmp/com-can-test-ubuntu20-appimage"
export APPIMAGE_TOOLS_DIR="/tmp/com-can-test-appimage-tools"

"$PROJECT_DIR/ci/build_linux_appimage.sh"

APPIMAGE_PATH="$APPIMAGE_OUTPUT_DIR/$OUTPUT_NAME"
echo "执行 Ubuntu AppImage 冒烟测试..."
printf '0\n' | APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGE_PATH" --tui
