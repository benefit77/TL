#!/usr/bin/env bash
set -euo pipefail

APP_NAME="COM_and_RJ45_TEST"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

APP_BINARY="${APP_BINARY:-$PROJECT_DIR/$APP_NAME}"
OUTPUT_DIR="${APPIMAGE_OUTPUT_DIR:-$PROJECT_DIR/dist}"
OUTPUT_NAME="${APPIMAGE_OUTPUT_NAME:-${APP_NAME}-x86_64.AppImage}"
WORK_DIR="${APPIMAGE_WORK_DIR:-$PROJECT_DIR/.appimage-build}"
TOOLS_DIR="${APPIMAGE_TOOLS_DIR:-$PROJECT_DIR/.appimage-tools}"
APPDIR="$WORK_DIR/AppDir"

QMAKE_BIN="${QMAKE:-$(command -v qmake-qt5 || command -v qmake || true)}"
if [[ -z "$QMAKE_BIN" ]]; then
    echo "错误：未找到 qmake-qt5 或 qmake" >&2
    exit 1
fi
if [[ ! -x "$APP_BINARY" ]]; then
    echo "错误：未找到可执行文件 $APP_BINARY" >&2
    exit 1
fi

mkdir -p "$WORK_DIR" "$TOOLS_DIR" "$OUTPUT_DIR"

download()
{
    local url="$1"
    local destination="$2"
    local temporary="${destination}.download"

    echo "下载 $(basename "$destination")..."
    if command -v curl >/dev/null 2>&1; then
        curl --fail --location --retry 3 --retry-delay 2 \
            --connect-timeout 20 --output "$temporary" "$url"
    elif command -v wget >/dev/null 2>&1; then
        wget --tries=3 --timeout=30 --output-document="$temporary" "$url"
    else
        echo "错误：需要 curl 或 wget 下载 AppImage 工具" >&2
        exit 1
    fi
    mv "$temporary" "$destination"
    chmod +x "$destination"
}

LINUXDEPLOY="$TOOLS_DIR/linuxdeploy-x86_64.AppImage"
QT_PLUGIN="$TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage"

if [[ ! -x "$LINUXDEPLOY" ]]; then
    download \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" \
        "$LINUXDEPLOY"
fi
if [[ ! -x "$QT_PLUGIN" ]]; then
    download \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" \
        "$QT_PLUGIN"
fi
ln -sf "$(basename "$QT_PLUGIN")" "$TOOLS_DIR/linuxdeploy-plugin-qt"

rm -rf "$APPDIR"
mkdir -p \
    "$APPDIR/usr/bin/cx" \
    "$APPDIR/usr/bin/zy" \
    "$APPDIR/usr/bin/libucan2" \
    "$APPDIR/usr/bin/u4282" \
    "$APPDIR/usr/bin/sd64122" \
    "$APPDIR/usr/bin/seavo" \
    "$APPDIR/usr/lib" \
    "$APPDIR/apprun-hooks" \
    "$APPDIR/usr/share/applications" \
    "$APPDIR/usr/share/icons/hicolor/256x256/apps"

install -m 0755 "$APP_BINARY" "$APPDIR/usr/bin/$APP_NAME"
install -m 0644 \
    "$PROJECT_DIR/COM_and_CAN_TEST.ini" \
    "$APPDIR/usr/bin/COM_and_CAN_TEST.ini"
install -m 0644 \
    "$PROJECT_DIR/SeavoGPIO.ini" \
    "$APPDIR/usr/bin/SeavoGPIO.ini"
install -m 0644 \
    "$PROJECT_DIR/XinchenGPIO.ini" \
    "$APPDIR/usr/bin/XinchenGPIO.ini"
install -m 0644 \
    "$PROJECT_DIR/YanyuGPIO.ini" \
    "$APPDIR/usr/bin/YanyuGPIO.ini"

copy_optional()
{
    local source="$1"
    local destination="$2"
    if [[ -f "$source" ]]; then
        install -m 0755 "$source" "$destination"
        echo "已打包 $(basename "$source")"
    fi
}

copy_can_shared_libraries()
{
    local source_dir="$1"
    local destination_dir="$2"
    if [[ ! -d "$source_dir" ]]; then
        return
    fi

    while IFS= read -r -d '' source; do
        local base
        base="$(basename "$source")"
        install -m 0755 "$source" "$destination_dir/$base"
        echo "已打包 CAN 库 $base"
    done < <(find "$source_dir" -maxdepth 1 \
        \( -type f -o -type l \) \
        \( -name '*.so' -o -name '*.so.*' \) \
        -print0)
}

copy_legacy_library_if_missing()
{
    local source="$1"
    local destination="$2"
    if [[ -f "$source" && ! -f "$destination" ]]; then
        copy_optional "$source" "$destination"
    fi
}

copy_can_shared_libraries \
    "$PROJECT_DIR/can/linux/cx" \
    "$APPDIR/usr/bin/cx"
copy_legacy_library_if_missing \
    "$PROJECT_DIR/cx/libcontrolcan.so" \
    "$APPDIR/usr/bin/cx/libcontrolcan.so"

copy_can_shared_libraries \
    "$PROJECT_DIR/can/linux/zy" \
    "$APPDIR/usr/bin/zy"
copy_legacy_library_if_missing \
    "$PROJECT_DIR/zy/libusbcan.so" \
    "$APPDIR/usr/bin/zy/libusbcan.so"

copy_can_shared_libraries \
    "$PROJECT_DIR/can/linux/tl" \
    "$APPDIR/usr/bin/libucan2"
copy_legacy_library_if_missing \
    "$PROJECT_DIR/libucan2/libucan2.so" \
    "$APPDIR/usr/bin/libucan2/libucan2.so"
copy_legacy_library_if_missing \
    "$PROJECT_DIR/libucan2/libucan2_dev2.so" \
    "$APPDIR/usr/bin/libucan2/libucan2_dev2.so"
copy_optional \
    "$PROJECT_DIR/../U4282/TCA_GPIO_RW/TCA_GPIO_RW/libSvApi.so" \
    "$APPDIR/usr/bin/u4282/libSvApi.so"
copy_optional \
    "$PROJECT_DIR/../U4282/TCA_GPIO_RW/TCA_GPIO_RW/libSvApi.so" \
    "$APPDIR/usr/bin/sd64122/libSvApi.so"
copy_optional \
    "$PROJECT_DIR/../U4282/TCA_GPIO_RW/TCA_GPIO_RW/libSvApi.so" \
    "$APPDIR/usr/bin/seavo/libSvApi.so"
copy_optional "$PROJECT_DIR/sio_gpio.ko" \
    "$APPDIR/usr/bin/sio_gpio.ko"

# AppImage 工具默认会把 libusb 当作系统库排除，但同星 CAN 驱动和
# CentOS 7 构建出的可执行文件都依赖它，因此必须显式打进 AppDir。
LIBUSB_PATH="$(ldconfig -p 2>/dev/null \
    | awk '$1 == "libusb-1.0.so.0" && /x86-64/ { print $NF; exit }')"
if [[ -z "$LIBUSB_PATH" ]]; then
    LIBUSB_PATH="$(find /usr/lib64 /usr/lib /lib64 /lib \
        -name 'libusb-1.0.so.0' -print -quit 2>/dev/null || true)"
fi
if [[ -n "$LIBUSB_PATH" && -e "$LIBUSB_PATH" ]]; then
    install -m 0755 "$LIBUSB_PATH" "$APPDIR/usr/lib/libusb-1.0.so.0"
    echo "已显式打包 libusb-1.0.so.0"
else
    echo "警告：未找到 libusb-1.0.so.0，厂家 USB CAN 驱动可能无法加载" >&2
fi

DESKTOP_FILE="$APPDIR/usr/share/applications/${APP_NAME}.desktop"
cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=${APP_NAME}
Comment=COM, CAN, GPIO and watchdog test utility
Exec=${APP_NAME}
Icon=${APP_NAME}
Terminal=false
Categories=Development;Debugger;
EOF
cp "$DESKTOP_FILE" "$APPDIR/$APP_NAME.desktop"

ICON_FILE="$APPDIR/usr/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
base64 -d > "$ICON_FILE" <<'EOF'
iVBORw0KGgoAAAANSUhEUgAAAQAAAAEACAYAAABccqhmAAADDUlEQVR42u3UAQ0AIAhFQUoYkZ42kxig3t+uAGwvjpl9u3ACMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEws2cDsHIDTQQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABAAQAEAAAAEABAAQAEAAAAEABAAQAEAAAAEABAAQAEAAAAEABAAQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABAAQAEABAAAABAAQAEABAAAABAAQAEABAAAABAAQAEABAAAABAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABMATQAAAAQAEABAAQAAAAQAEABAAQAAAAQAEABAAQAAAAQAEABAAQAAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQAB8AQQAEAAAAEABAAQAEAAAAEABAAQAEAAAAEABAAQAEAAAAEABAAQAEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAA8AQQAEABAAAABAAQAEABAAAABAAQAEABAAAABAAQAEABAAAABAAQAEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAAEAARAAEAABAAEQABAAAQABEAAQAE8AAQAEABAAQAAAAQAEABAAQAAAAQAEABAAQAAAAQAEABAAQAAAAQAEAARAAEAAOgJgZvdOAMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMwEwMzGrgDdGdt/pFaw6AAAAABJRU5ErkJggg==
EOF
cp "$ICON_FILE" "$APPDIR/$APP_NAME.png"

cat > "$APPDIR/apprun-hooks/10-bundled-libraries.sh" <<'EOF'
appdir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
library_path="$appdir/usr/lib"
if [ -n "${APPIMAGE:-}" ]; then
    appimage_dir="$(dirname "$APPIMAGE")"
    library_path="$appimage_dir:$appimage_dir/cx:$appimage_dir/zy:$appimage_dir/libucan2:$appimage_dir/can/linux/cx:$appimage_dir/can/linux/zy:$appimage_dir/can/linux/tl:$appimage_dir/u4282:$appimage_dir/u4282/linux:$appimage_dir/sd64122:$appimage_dir/sd64122/linux:$appimage_dir/seavo:$appimage_dir/seavo/linux:$library_path"
fi
library_path="$library_path:$appdir/usr/bin/cx:$appdir/usr/bin/zy:$appdir/usr/bin/libucan2:$appdir/usr/bin/u4282:$appdir/usr/bin/sd64122:$appdir/usr/bin/seavo"
export LD_LIBRARY_PATH="$library_path${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
EOF

echo "使用 linuxdeploy 收集 Qt 和系统依赖..."
export APPIMAGE_EXTRACT_AND_RUN=1
export ARCH=x86_64
export QMAKE="$QMAKE_BIN"
export PATH="$(dirname "$QMAKE_BIN"):$TOOLS_DIR:$PATH"

cd "$WORK_DIR"
rm -f "$APP_NAME"-*.AppImage
"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/$APP_NAME" \
    --desktop-file "$DESKTOP_FILE" \
    --icon-file "$ICON_FILE" \
    --plugin qt

# AppImage 默认排除 libGL/X11/libusb 等系统库。为了兼容最小化的
# Ubuntu 18.04/CentOS 7.9，递归补齐除 glibc 和 C++ 运行时之外的依赖。
declare -A bundled_libraries=()

bundle_library()
{
    local source="$1"
    local base=""
    if [[ -z "$source" || ! -e "$source" ]]; then
        return
    fi
    base="$(basename "$source")"
    case "$base" in
        libc.so.*|ld-linux*|libpthread.so.*|libm.so.*|libdl.so.*|librt.so.*|\
        libresolv.so.*|libnsl.so.*|libutil.so.*|libanl.so.*|\
        libstdc++.so.*|libgcc_s.so.*)
            return
            ;;
    esac
    if [[ -n "${bundled_libraries[$base]:-}" ]]; then
        return
    fi
    bundled_libraries["$base"]=1

    if [[ ! -e "$APPDIR/usr/lib/$base" ]]; then
        cp -L "$source" "$APPDIR/usr/lib/$base"
    fi

    while IFS= read -r dependency; do
        bundle_library "$dependency"
    done < <(ldd "$source" 2>/dev/null \
        | awk '/=> \// { print $3 } /^\t\// { print $1 } /^\// { print $1 }' \
        | sort -u)
}

while IFS= read -r elf_file; do
    while IFS= read -r dependency; do
        bundle_library "$dependency"
    done < <(ldd "$elf_file" 2>/dev/null \
        | awk '/=> \// { print $3 } /^\t\// { print $1 } /^\// { print $1 }' \
        | sort -u)
done < <(find "$APPDIR/usr" -type f \
    \( -name '*.so' -o -name '*.so.*' -o -perm /111 \) \
    -print | while IFS= read -r candidate; do
        if file -b "$candidate" | grep -q 'ELF'; then
            printf '%s\n' "$candidate"
        fi
    done)

"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --output appimage

GENERATED_APPIMAGE=""
for candidate in "$WORK_DIR/$APP_NAME"-*.AppImage; do
    if [[ -f "$candidate" ]]; then
        GENERATED_APPIMAGE="$candidate"
        break
    fi
done

if [[ -z "$GENERATED_APPIMAGE" ]]; then
    echo "错误：linuxdeploy 未生成 AppImage" >&2
    exit 1
fi

install -m 0755 "$GENERATED_APPIMAGE" "$OUTPUT_DIR/$OUTPUT_NAME"
echo "AppImage 构建完成：$OUTPUT_DIR/$OUTPUT_NAME"
