#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/.." && pwd)"

QT_VERSION_REQUIRED="5.6.3"
QT_INSTALLER_URL="https://download.qt.io/archive/qt/5.6/5.6.3/qt-opensource-windows-x86-mingw492-5.6.3.exe"
QT_INSTALLER_MD5="78cfa7ccc842ec769b9f5bec9397d4be"
QT_ROOT="${REPO_DIR}/build/xp-qt563"
QT_INSTALLER="${REPO_DIR}/build/qt563-installer.exe"
INSTALLER_PART="${QT_INSTALLER}.part"
INSTALLER_LOG="${REPO_DIR}/build/qt563-install.log"
QML_TEMPLATE="${SCRIPT_DIR}/install_qt563.qs"
QML_SCRIPT="${REPO_DIR}/build/install_qt563.qs"
BUILD_ROOT="${REPO_DIR}/build/windows-xp"
PACKAGE_NAME="COM_and_RJ45_TEST-windows-xp"
STAGE_ROOT="${REPO_DIR}/build/xp-package"
PACKAGE_ROOT="${STAGE_ROOT}/${PACKAGE_NAME}"
ZIP_PATH="${REPO_DIR}/dist/${PACKAGE_NAME}.zip"

trap 'rc=$?; echo "::error title=Windows XP build failed::script line ${LINENO}, exit ${rc}: ${BASH_COMMAND}"; exit ${rc}' ERR

report_log_errors()
{
    local title="$1"
    local log_file="$2"
    local summary

    summary="$(tr -d '\r' < "$log_file" | tail -n 20 | paste -sd ' ' -)"
    summary="${summary//%/%25}"
    echo "::error title=${title}::${summary}"
    if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
        {
            echo "## ${title}"
            echo '```text'
            cat "$log_file"
            echo '```'
        } >> "$GITHUB_STEP_SUMMARY"
    fi
    cat "$log_file" >&2
}

find_qt_executable()
{
    local exact_pattern="$1"
    local fallback_name="$2"
    local found

    found="$(find "$QT_ROOT" -type f -path "$exact_pattern" -print -quit 2>/dev/null || true)"
    if [[ -z "$found" ]]; then
        found="$(find "$QT_ROOT" -type f -name "$fallback_name" -print -quit 2>/dev/null || true)"
    fi
    printf '%s' "$found"
}

mkdir -p "${REPO_DIR}/build"

QMAKE_PATH="$(find_qt_executable '*/5.6/mingw49_32/bin/qmake.exe' qmake.exe)"
if [[ -z "$QMAKE_PATH" ]]; then
    echo "下载 Qt 5.6.3 MinGW 32 位离线安装包..."
    rm -rf "$QT_ROOT"
    mkdir -p "$QT_ROOT"

    if [[ -f "$QT_INSTALLER" ]]; then
        existing_md5="$(md5sum "$QT_INSTALLER" | awk '{print $1}')"
    else
        existing_md5=""
    fi
    if [[ "$existing_md5" != "$QT_INSTALLER_MD5" ]]; then
        curl --fail --location --retry 3 --retry-delay 2 \
            --connect-timeout 30 \
            --output "$INSTALLER_PART" "$QT_INSTALLER_URL"
        downloaded_md5="$(md5sum "$INSTALLER_PART" | awk '{print $1}')"
        if [[ "$downloaded_md5" != "$QT_INSTALLER_MD5" ]]; then
            echo "错误：Qt 5.6.3 安装包 MD5 校验失败: $downloaded_md5" >&2
            exit 1
        fi
        mv "$INSTALLER_PART" "$QT_INSTALLER"
    fi

    if command -v cygpath >/dev/null 2>&1; then
        QT_ROOT_FOR_QML="$(cygpath -m "$QT_ROOT")"
    else
        QT_ROOT_FOR_QML="$(cd "$REPO_DIR" && pwd -W)/build/xp-qt563"
    fi
    sed "s|@QT_ROOT@|${QT_ROOT_FOR_QML}|g" "$QML_TEMPLATE" > "$QML_SCRIPT"

    echo "安装 Qt ${QT_VERSION_REQUIRED} 与 MinGW 4.9.2 32 位组件..."
    INSTALLER_CMD=(
        "$QT_INSTALLER"
        --no-force-installations
        --script "$QML_SCRIPT"
    )
    if command -v timeout >/dev/null 2>&1; then
        INSTALLER_CMD=(timeout 1200 "${INSTALLER_CMD[@]}")
    fi
    if ! "${INSTALLER_CMD[@]}" >"$INSTALLER_LOG" 2>&1; then
        report_log_errors "Qt 5.6.3 installer" "$INSTALLER_LOG"
        exit 1
    fi
    cat "$INSTALLER_LOG"

    QMAKE_PATH="$(find_qt_executable '*/5.6/mingw49_32/bin/qmake.exe' qmake.exe)"
    if [[ -z "$QMAKE_PATH" ]]; then
        {
            echo "Qt installer returned success but qmake.exe was not found."
            echo '```text'
            find "$QT_ROOT" -maxdepth 5 -print | sort
            echo '```'
        } >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
        echo "错误：安装完成后未找到 Qt 5.6.3 qmake.exe" >&2
        exit 1
    fi
fi

QT_BIN="$(dirname "$QMAKE_PATH")"
GXX_PATH="$(find_qt_executable '*/mingw492_32/bin/g++.exe' g++.exe)"
MINGW_BIN="$(dirname "$GXX_PATH")"
OBJDUMP_PATH="${MINGW_BIN}/objdump.exe"
WINDEPLOYQT_PATH="${QT_BIN}/windeployqt.exe"
MAKE_PATH="${MINGW_BIN}/mingw32-make.exe"
if [[ ! -f "$MAKE_PATH" ]]; then
    MAKE_PATH="${MINGW_BIN}/make.exe"
fi

for required_tool in "$QMAKE_PATH" "$GXX_PATH" "$OBJDUMP_PATH" "$WINDEPLOYQT_PATH" "$MAKE_PATH"; do
    if [[ -z "$required_tool" || ! -f "$required_tool" ]]; then
        echo "错误：Windows XP 工具链缺少文件: ${required_tool:-<empty>}" >&2
        exit 1
    fi
done

chmod +x "$QT_BIN"/*.exe "$MINGW_BIN"/*.exe 2>/dev/null || true
export PATH="${QT_BIN}:${MINGW_BIN}:${PATH}"

QT_VERSION="$("$QMAKE_PATH" -query QT_VERSION | tr -d '\r')"
if [[ "$QT_VERSION" != "$QT_VERSION_REQUIRED" ]]; then
    echo "错误：需要 Qt ${QT_VERSION_REQUIRED}，实际为 ${QT_VERSION}" >&2
    exit 1
fi
echo "Qt: ${QT_VERSION}"
echo "qmake: ${QMAKE_PATH}"
echo "MinGW: $("$GXX_PATH" --version | head -n 1)"

rm -rf "$BUILD_ROOT"
mkdir -p "$BUILD_ROOT"
cd "$BUILD_ROOT"

QMAKE_LOG="${BUILD_ROOT}/qmake.log"
MAKE_LOG="${BUILD_ROOT}/make.log"

echo "使用 COM_and_CAN_TEST 项目构建 Windows XP 版本..."
if ! "$QMAKE_PATH" \
        "../../COM_and_CAN_TEST/COM_and_RJ45_TEST.pro" \
        CONFIG+=release \
        CONFIG-=debug \
        CONFIG-=debug_and_release \
        CONFIG+=windows_xp \
        >"$QMAKE_LOG" 2>&1; then
    report_log_errors "Windows XP qmake" "$QMAKE_LOG"
    exit 1
fi
cat "$QMAKE_LOG"

if ! "$MAKE_PATH" -j2 >"$MAKE_LOG" 2>&1; then
    report_log_errors "Windows XP make" "$MAKE_LOG"
    exit 1
fi
cat "$MAKE_LOG"

APP_PATH="${BUILD_ROOT}/COM_and_RJ45_TEST_XP.exe"
test -f "$APP_PATH"

echo "检查 Windows XP PE 架构和子系统版本..."
"$OBJDUMP_PATH" -f "$APP_PATH" > "${BUILD_ROOT}/objdump-file.txt"
"$OBJDUMP_PATH" -p "$APP_PATH" > "${BUILD_ROOT}/objdump-private.txt"
grep -q 'file format pei-i386' "${BUILD_ROOT}/objdump-file.txt"
grep -Eq 'MajorSubsystemVersion[[:space:]]+5' "${BUILD_ROOT}/objdump-private.txt"
grep -Eq 'MinorSubsystemVersion[[:space:]]+1' "${BUILD_ROOT}/objdump-private.txt"
grep -Eq 'Subsystem[[:space:]]+00000002' "${BUILD_ROOT}/objdump-private.txt"

rm -rf "$STAGE_ROOT"
mkdir -p "$PACKAGE_ROOT"
cp "$APP_PATH" "${PACKAGE_ROOT}/COM_and_RJ45_TEST_XP.exe"
cp "$PROJECT_DIR/COM_and_CAN_TEST.ini" "$PACKAGE_ROOT/"
cp "$PROJECT_DIR/SeavoGPIO.ini" "$PACKAGE_ROOT/"
cp "$PROJECT_DIR/XinchenGPIO.ini" "$PACKAGE_ROOT/"
cp "$PROJECT_DIR/YanyuGPIO.ini" "$PACKAGE_ROOT/"
cp "$PROJECT_DIR/README.md" "$PACKAGE_ROOT/README.md"

cd "$PACKAGE_ROOT"
WINDEPLOY_LOG="${BUILD_ROOT}/windeployqt.log"
if ! "$WINDEPLOYQT_PATH" \
        --release \
        --compiler-runtime \
        --no-translations \
        --no-opengl-sw \
        "COM_and_RJ45_TEST_XP.exe" >"$WINDEPLOY_LOG" 2>&1; then
    report_log_errors "Windows XP windeployqt" "$WINDEPLOY_LOG"
    exit 1
fi
cat "$WINDEPLOY_LOG"

for required_file in \
    Qt5Core.dll \
    Qt5Gui.dll \
    Qt5Widgets.dll \
    Qt5SerialPort.dll \
    platforms/qwindows.dll; do
    if [[ ! -f "$required_file" ]]; then
        echo "错误：windeployqt 未生成 ${required_file}" >&2
        exit 1
    fi
done

while IFS= read -r -d '' pe_file; do
    "$OBJDUMP_PATH" -f "$pe_file" | grep -q 'file format pei-i386'
done < <(find "$PACKAGE_ROOT" -type f \( -name '*.exe' -o -name '*.dll' \) -print0)

NON_XP_IMPORT_PATTERN='api-ms-win-|ucrtbase\.dll|vcruntime[0-9]*\.dll|msvcp[0-9]*\.dll|kernelbase\.dll'
while IFS= read -r -d '' pe_file; do
    if "$OBJDUMP_PATH" -p "$pe_file" \
            | grep -Eiq "DLL Name:.*(${NON_XP_IMPORT_PATTERN})"; then
        echo "错误：发现不兼容 Windows XP 的运行库依赖: $pe_file" >&2
        "$OBJDUMP_PATH" -p "$pe_file" \
            | grep -Ei "DLL Name:.*(${NON_XP_IMPORT_PATTERN})" >&2
        exit 1
    fi
done < <(find "$PACKAGE_ROOT" -type f \( -name '*.exe' -o -name '*.dll' \) -print0)

mkdir -p "${REPO_DIR}/dist"
cd "$STAGE_ROOT"
7z a -tzip "$ZIP_PATH" "$PACKAGE_NAME" >/dev/null
7z l "$ZIP_PATH" | grep -q 'COM_and_RJ45_TEST_XP.exe'
7z l "$ZIP_PATH" | grep -q 'platforms/qwindows.dll'
echo "Windows XP 包构建完成：${ZIP_PATH}"
