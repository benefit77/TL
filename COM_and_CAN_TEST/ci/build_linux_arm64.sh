#!/usr/bin/env bash
set -euo pipefail

trap 'rc=$?; echo "::error title=ARM64 build failed::script line ${LINENO}, exit ${rc}: ${BASH_COMMAND}"; exit ${rc}' ERR

report_log_errors()
{
    local log_file="$1"
    local summary
    summary="$(tr -d '\r' < "$log_file" | tail -n 20 | paste -sd ' ' -)"
    summary="${summary//%/%25}"
    echo "::error title=ARM64 command output::${summary}"
    if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
        {
            echo '## ARM64 command output'
            echo '```text'
            cat "$log_file"
            echo '```'
        } >> "$GITHUB_STEP_SUMMARY"
    fi
    cat "$log_file" >&2
}

export DEBIAN_FRONTEND=noninteractive

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
OUTPUT_DIR="${ARM64_OUTPUT_DIR:-$(cd "$PROJECT_DIR/.." && pwd)/dist/arm64}"
BUILD_DIR="/tmp/com-can-test-arm64-build"
PACKAGE_NAME="COM_and_RJ45_TEST-linux-aarch64"
PACKAGE_PARENT="$(mktemp -d /tmp/com-can-test-arm64-package.XXXXXX)"
PACKAGE_ROOT="${PACKAGE_PARENT}/${PACKAGE_NAME}"

apt-get update
apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    file \
    libgl1-mesa-dev \
    libqt5serialport5-dev \
    libusb-1.0-0-dev \
    make \
    patchelf \
    qt5-qmake \
    qtbase5-dev \
    qtbase5-dev-tools

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

QMAKE_BIN="/usr/lib/qt5/bin/qmake"
if [[ ! -x "$QMAKE_BIN" ]]; then
    QMAKE_BIN="$(command -v qmake-qt5 || command -v qmake)"
fi
test -x "$QMAKE_BIN"

echo "在 ARM64 Ubuntu 18.04 中编译，Qt $("$QMAKE_BIN" -query QT_VERSION)..."
QMAKE_LOG="/tmp/com-can-test-arm64-qmake.log"
MAKE_LOG="/tmp/com-can-test-arm64-make.log"
if ! "$QMAKE_BIN" "$PROJECT_DIR/COM_and_RJ45_TEST.pro" \
        CONFIG+=release CONFIG-=debug CONFIG-=debug_and_release \
        >"$QMAKE_LOG" 2>&1; then
    echo "qmake 失败：" >&2
    report_log_errors "$QMAKE_LOG"
    exit 1
fi
cat "$QMAKE_LOG"

if ! make -j"$(nproc)" >"$MAKE_LOG" 2>&1; then
    echo "make 失败：" >&2
    report_log_errors "$MAKE_LOG"
    exit 1
fi
cat "$MAKE_LOG"

BINARY="$BUILD_DIR/COM_and_RJ45_TEST"
test -x "$BINARY"
file "$BINARY"

mkdir -p \
    "$PACKAGE_ROOT/lib" \
    "$PACKAGE_ROOT/qt-plugins" \
    "$PACKAGE_ROOT/can/arm64/cx" \
    "$PACKAGE_ROOT/can/arm64/zy" \
    "$PACKAGE_ROOT/can/arm64/tl" \
    "$PACKAGE_ROOT/xinchen"

install -m 0755 "$BINARY" "$PACKAGE_ROOT/COM_and_RJ45_TEST"
install -m 0644 "$PROJECT_DIR/COM_and_CAN_TEST.ini" "$PACKAGE_ROOT/"
install -m 0644 "$PROJECT_DIR/SeavoGPIO.ini" "$PACKAGE_ROOT/"
install -m 0644 "$PROJECT_DIR/XinchenGPIO.ini" "$PACKAGE_ROOT/"
install -m 0644 "$PROJECT_DIR/YanyuGPIO.ini" "$PACKAGE_ROOT/"
install -m 0644 "$PROJECT_DIR/README.md" "$PACKAGE_ROOT/"
install -m 0644 "$PROJECT_DIR/can/README.md" "$PACKAGE_ROOT/can/"
install -m 0644 "$PROJECT_DIR/can/arm64/README.md" "$PACKAGE_ROOT/can/arm64/"

if compgen -G "$PROJECT_DIR/can/arm64/tl/*.so*" >/dev/null; then
    cp -a "$PROJECT_DIR/can/arm64/tl/." "$PACKAGE_ROOT/can/arm64/tl/"
fi
printf '当前仓库未提供芯辰/创芯 ARM64 libcontrolcan.so，请按厂家资料补充。\n' \
    > "$PACKAGE_ROOT/can/arm64/cx/README.txt"
printf '当前仓库未提供致远 ARM64 libusbcan.so，请按厂家资料补充。\n' \
    > "$PACKAGE_ROOT/can/arm64/zy/README.txt"

install -m 0644 "$PROJECT_DIR/gpiowdt/third_party/xinchen/README.md" \
    "$PACKAGE_ROOT/xinchen/README.md"
cp -a "$PROJECT_DIR/gpiowdt/third_party/xinchen/linux-driver" \
    "$PACKAGE_ROOT/xinchen/"

QT_PLUGIN_DIR="$("$QMAKE_BIN" -query QT_INSTALL_PLUGINS)"
for plugin_dir in platforms xcbglintegrations platformthemes styles imageformats iconengines; do
    if [[ -d "$QT_PLUGIN_DIR/$plugin_dir" ]]; then
        mkdir -p "$PACKAGE_ROOT/qt-plugins/$plugin_dir"
        cp -a "$QT_PLUGIN_DIR/$plugin_dir/." \
            "$PACKAGE_ROOT/qt-plugins/$plugin_dir/"
    fi
done

declare -A bundled_libraries=()

bundle_library()
{
    local source="$1"
    local base=""
    if [[ -z "$source" || ! -e "$source" ]]; then
        return
    fi
    base="$(basename "$source")"
    source="$(readlink -f "$source")"
    case "$base" in
        libc.so.*|ld-linux*|linux-vdso*|libpthread.so.*|libm.so.*|libdl.so.*|\
        librt.so.*|libresolv.so.*|libnsl.so.*|libutil.so.*|libanl.so.*)
            return
            ;;
    esac
    if [[ -n "${bundled_libraries[$base]:-}" ]]; then
        return
    fi
    bundled_libraries["$base"]=1

    if [[ ! -e "$PACKAGE_ROOT/lib/$base" ]]; then
        cp -L "$source" "$PACKAGE_ROOT/lib/$base"
    fi

    while IFS= read -r dependency; do
        bundle_library "$dependency"
    done < <(ldd "$source" 2>/dev/null \
        | awk '/=> \// { print $3 } /^\t\// { print $1 } /^\// { print $1 }' \
        | sort -u)
}

bundle_elf_tree()
{
    local root="$1"
    if [[ ! -e "$root" ]]; then
        return
    fi
    while IFS= read -r -d '' candidate; do
        if file -b "$candidate" | grep -q 'ELF'; then
            while IFS= read -r dependency; do
                bundle_library "$dependency"
            done < <(ldd "$candidate" 2>/dev/null \
                | awk '/=> \// { print $3 } /^\t\// { print $1 } /^\// { print $1 }' \
                | sort -u)
        fi
    done < <(find "$root" -type f -print0)
}

bundle_elf_tree "$PACKAGE_ROOT/COM_and_RJ45_TEST"
bundle_elf_tree "$PACKAGE_ROOT/qt-plugins"
bundle_elf_tree "$PACKAGE_ROOT/can/arm64/tl"

cat > "$PACKAGE_ROOT/qt.conf" <<'EOF'
[Paths]
Plugins = qt-plugins
EOF

cat > "$PACKAGE_ROOT/run.sh" <<'EOF'
#!/bin/sh
BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
export QT_QPA_PLATFORM_PLUGIN_PATH="$BASE_DIR/qt-plugins"
export QT_PLUGIN_PATH="$BASE_DIR/qt-plugins"
export LD_LIBRARY_PATH="$BASE_DIR/lib:$BASE_DIR/can/arm64/tl${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$BASE_DIR/COM_and_RJ45_TEST" "$@"
EOF
chmod +x "$PACKAGE_ROOT/run.sh"

patchelf --set-rpath '$ORIGIN/lib:$ORIGIN/can/arm64/tl' \
    "$PACKAGE_ROOT/COM_and_RJ45_TEST"

while IFS= read -r -d '' shared_object; do
    patchelf --set-rpath '$ORIGIN:$ORIGIN/../../../lib' "$shared_object"
done < <(find "$PACKAGE_ROOT/can/arm64/tl" -type f -name '*.so*' -print0)

while IFS= read -r -d '' plugin; do
    patchelf --set-rpath '$ORIGIN/../../lib' "$plugin"
done < <(find "$PACKAGE_ROOT/qt-plugins" -type f -name '*.so*' -print0)

cat > "$PACKAGE_ROOT/README.ARM64.md" <<'EOF'
# COM_and_RJ45_TEST Linux ARM64 便携包

- 架构：aarch64 / ARM64
- 构建基线：Ubuntu 18.04 ARM64
- 启动终端模式：`./run.sh --tui`
- 启动图形界面：`./run.sh --gui`

包内已包含 Qt 运行库、Qt 插件和 libusb。`can/arm64/tl` 包含同星
`libucan2.so`、`libucan2_dev2.so`。当前未提供创芯和致远 ARM64 库，
对应目录中有说明文件。
EOF

echo "通过 run.sh 执行 ARM64 终端模式冒烟测试..."
printf '0\n' | "$PACKAGE_ROOT/run.sh" --tui

mkdir -p "$OUTPUT_DIR"
tar -C "$PACKAGE_PARENT" -czf "${OUTPUT_DIR}/${PACKAGE_NAME}.tar.gz" \
    "$PACKAGE_NAME"
tar -tzf "${OUTPUT_DIR}/${PACKAGE_NAME}.tar.gz" >/dev/null
echo "ARM64 便携包构建完成：${OUTPUT_DIR}/${PACKAGE_NAME}.tar.gz"
