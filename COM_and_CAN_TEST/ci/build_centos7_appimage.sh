#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${CENTOS_BUILD_DIR:-/tmp/com-can-test-centos7-build}"
OUTPUT_DIR="${APPIMAGE_OUTPUT_DIR:-/workspace/dist/centos7}"
OUTPUT_NAME="${APPIMAGE_OUTPUT_NAME:-COM_and_RJ45_TEST-centos7-x86_64.AppImage}"

cat > /etc/yum.repos.d/CentOS-Base.repo <<'EOF'
[base]
name=CentOS-7.9.2009 - Base
baseurl=https://vault.centos.org/7.9.2009/os/$basearch/
gpgcheck=1
gpgkey=file:///etc/pki/rpm-gpg/RPM-GPG-KEY-CentOS-7

[updates]
name=CentOS-7.9.2009 - Updates
baseurl=https://vault.centos.org/7.9.2009/updates/$basearch/
gpgcheck=1
gpgkey=file:///etc/pki/rpm-gpg/RPM-GPG-KEY-CentOS-7

[extras]
name=CentOS-7.9.2009 - Extras
baseurl=https://vault.centos.org/7.9.2009/extras/$basearch/
gpgcheck=1
gpgkey=file:///etc/pki/rpm-gpg/RPM-GPG-KEY-CentOS-7

[epel-archive]
name=EPEL 7 Archive
baseurl=https://archives.fedoraproject.org/pub/archive/epel/7/$basearch/
enabled=1
gpgcheck=0
EOF

find /etc/yum.repos.d -maxdepth 1 -type f -name 'CentOS-*.repo' \
    ! -name 'CentOS-Base.repo' -delete

yum clean all
yum makecache
yum install -y \
    ca-certificates \
    chrpath \
    curl \
    file \
    gcc \
    gcc-c++ \
    libusbx-devel \
    make \
    mesa-libGL \
    patchelf \
    qt5-qtbase-devel \
    qt5-qtserialport-devel \
    which

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

echo "在 CentOS 7.9 中编译 Qt ${QTVERSION:-系统 Qt 5} 项目..."
cd "$BUILD_DIR"
qmake-qt5 "$PROJECT_DIR/COM_and_RJ45_TEST.pro" \
    CONFIG+=release CONFIG-=debug CONFIG-=debug_and_release
make -j"$(nproc)"

export QMAKE="$(command -v qmake-qt5)"
export APP_BINARY="$BUILD_DIR/COM_and_RJ45_TEST"
export APPIMAGE_OUTPUT_DIR="$OUTPUT_DIR"
export APPIMAGE_OUTPUT_NAME="$OUTPUT_NAME"
export APPIMAGE_WORK_DIR="/tmp/com-can-test-appimage-work"
export APPIMAGE_TOOLS_DIR="/tmp/com-can-test-appimage-tools"

"$PROJECT_DIR/ci/build_linux_appimage.sh"

APPIMAGE_PATH="$APPIMAGE_OUTPUT_DIR/$OUTPUT_NAME"
echo "在 CentOS 7.9 中执行 AppImage 终端模式冒烟测试..."
printf '0\n' | APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGE_PATH" --tui
