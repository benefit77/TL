#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_DIR="$(cd "$PROJECT_DIR/.." && pwd)"

TOOLCHAIN_URL="https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/tools_mingw/qt.tools.win32_mingw492/4.9.2-1i686-4.9.2-release-posix-dwarf-rt_v3-rev1.7z"
WORK_ROOT="${REPO_DIR}/build/xp-toolchain"
TOOLCHAIN_ROOT="${WORK_ROOT}/mingw492"
ARCHIVE_PATH="${WORK_ROOT}/mingw492.7z"
BUILD_ROOT="${REPO_DIR}/build/xp-native"
PACKAGE_NAME="COM_and_RJ45_TEST-windows-xp"
PACKAGE_ROOT="${PACKAGE_NAME}"

trap 'rc=$?; echo "::error title=Windows XP build failed::script line ${LINENO}, exit ${rc}: ${BASH_COMMAND}"; exit ${rc}' ERR

GCC_PATH="$(find "${TOOLCHAIN_ROOT}" -type f -name gcc.exe -print -quit 2>/dev/null || true)"
if [[ -z "$GCC_PATH" ]]; then
    rm -rf "$TOOLCHAIN_ROOT"
    mkdir -p "$TOOLCHAIN_ROOT" "$WORK_ROOT"
    echo "下载 Qt 官方 MinGW 4.9.2 32 位工具链..."
    curl --fail --location --retry 3 --retry-delay 2 \
        --connect-timeout 30 \
        --output "$ARCHIVE_PATH" "$TOOLCHAIN_URL"
    echo "解压 Windows XP 工具链..."
    (
        cd "$TOOLCHAIN_ROOT"
        7z x -y "$ARCHIVE_PATH" >/dev/null
    )
    GCC_PATH="$(find "${TOOLCHAIN_ROOT}" -type f -name gcc.exe -print -quit)"
fi

if [[ -z "$GCC_PATH" || ! -f "$GCC_PATH" ]]; then
    echo "错误：未找到 MinGW 4.9.2 gcc.exe" >&2
    exit 1
fi

TOOLCHAIN_BIN="$(dirname "$GCC_PATH")"
TOOLCHAIN_PREFIX="$(dirname "$TOOLCHAIN_BIN")"
OBJDUMP_PATH="$(dirname "$GCC_PATH")/objdump.exe"
STRIP_PATH="$(dirname "$GCC_PATH")/strip.exe"
test -f "$OBJDUMP_PATH"
test -f "$STRIP_PATH"
chmod +x "$TOOLCHAIN_BIN"/*.exe 2>/dev/null || true
export PATH="$TOOLCHAIN_BIN:$TOOLCHAIN_PREFIX/i686-w64-mingw32/bin:$PATH"

rm -rf "$BUILD_ROOT"
mkdir -p "$BUILD_ROOT"
APP_PATH="${BUILD_ROOT}/COM_and_RJ45_TEST_XP.exe"
COMPILE_LOG="${BUILD_ROOT}/gcc.log"
GCC_VERSION_LOG="${BUILD_ROOT}/gcc-version.log"

if "$GCC_PATH" --version >"$GCC_VERSION_LOG" 2>&1; then
    GCC_VERSION_RC=0
else
    GCC_VERSION_RC=$?
fi
if [[ "$GCC_VERSION_RC" -ne 0 ]]; then
    compiler_summary="$(tr -d '\r' < "$GCC_VERSION_LOG" | tail -n 20 | paste -sd ' ' -)"
    compiler_summary="${compiler_summary//%/%25}"
    echo "::error title=MinGW startup failed::exit ${GCC_VERSION_RC}, bytes $(wc -c < "$GCC_VERSION_LOG"): ${compiler_summary}"
    if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
        {
            echo '## Windows XP MinGW startup output'
            echo '```text'
            cat "$GCC_VERSION_LOG"
            echo '```'
        } >> "$GITHUB_STEP_SUMMARY"
    fi
    cat "$GCC_VERSION_LOG" >&2
    exit 1
fi
cat "$GCC_VERSION_LOG"

echo "使用 MinGW 4.9.2 构建 Windows XP 串口版..."
if (
    cd "$REPO_DIR"
    "$GCC_PATH" \
        -std=gnu99 \
        -O2 \
        -Wall -Wextra \
        -DWINVER=0x0501 \
        -D_WIN32_WINNT=0x0501 \
        -D__USE_MINGW_ANSI_STDIO=1 \
        -mwindows \
        -static \
        "COM_and_CAN_TEST/windows_xp/main.c" \
        -o "build/xp-native/COM_and_RJ45_TEST_XP.exe" \
        -Wl,--major-subsystem-version=5,--minor-subsystem-version=1 \
        -ladvapi32 \
        -lgdi32
) >"$COMPILE_LOG" 2>&1; then
    COMPILE_RC=0
else
    COMPILE_RC=$?
fi
if [[ "$COMPILE_RC" -ne 0 ]]; then
    compiler_summary="$(tr -d '\r' < "$COMPILE_LOG" | tail -n 20 | paste -sd ' ' -)"
    if [[ -z "$compiler_summary" ]]; then
        compiler_summary="compile command failed with no output: exit ${COMPILE_RC}, $GCC_PATH"
    fi
    compiler_summary="${compiler_summary//%/%25}"
    echo "::error title=MinGW compiler::exit ${COMPILE_RC}: ${compiler_summary}"
    if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
        {
            echo '## Windows XP MinGW compiler output'
            echo '```text'
            cat "$COMPILE_LOG"
            echo '```'
        } >> "$GITHUB_STEP_SUMMARY"
    fi
    cat "$COMPILE_LOG" >&2
    exit 1
fi
cat "$COMPILE_LOG"

"$STRIP_PATH" "$APP_PATH"
test -f "$APP_PATH"

echo "检查 PE 架构和 Windows XP 子系统版本..."
"$OBJDUMP_PATH" -f "$APP_PATH" > "${BUILD_ROOT}/objdump-file.txt"
"$OBJDUMP_PATH" -p "$APP_PATH" > "${BUILD_ROOT}/objdump-private.txt"
grep -q 'file format pei-i386' "${BUILD_ROOT}/objdump-file.txt"
grep -Eq 'MajorSubsystemVersion[[:space:]]+5' "${BUILD_ROOT}/objdump-private.txt"
grep -Eq 'MinorSubsystemVersion[[:space:]]+1' "${BUILD_ROOT}/objdump-private.txt"
grep -Eq 'Subsystem[[:space:]]+00000002' "${BUILD_ROOT}/objdump-private.txt"

while IFS= read -r imported_dll; do
    lower_dll="$(printf '%s' "$imported_dll" | tr -d '\r' | tr '[:upper:]' '[:lower:]')"
    case "$lower_dll" in
        kernel32.dll|user32.dll|gdi32.dll|advapi32.dll|msvcrt.dll)
            ;;
        *)
            echo "错误：发现可能的非 XP 运行库依赖: $imported_dll" >&2
            exit 1
            ;;
    esac
done < <(
    sed -n 's/^[[:space:]]*DLL Name:[[:space:]]*//p' \
        "${BUILD_ROOT}/objdump-private.txt" \
        | sort -u
)

STAGE_ROOT="${REPO_DIR}/build/xp-package"
rm -rf "$STAGE_ROOT"
mkdir -p "$STAGE_ROOT"
mkdir -p "${STAGE_ROOT}/${PACKAGE_ROOT}"
cp "$APP_PATH" "${STAGE_ROOT}/${PACKAGE_ROOT}/COM_and_RJ45_TEST_XP.exe"
cp "$PROJECT_DIR/windows_xp/README.md" \
    "${STAGE_ROOT}/${PACKAGE_ROOT}/README.md"

mkdir -p "$REPO_DIR/dist"
cd "$STAGE_ROOT"
7z a -tzip "$REPO_DIR/dist/${PACKAGE_NAME}.zip" "$PACKAGE_ROOT" >/dev/null
7z l "$REPO_DIR/dist/${PACKAGE_NAME}.zip" | grep -q 'COM_and_RJ45_TEST_XP.exe'
echo "Windows XP 串口包构建完成：$REPO_DIR/dist/${PACKAGE_NAME}.zip"
