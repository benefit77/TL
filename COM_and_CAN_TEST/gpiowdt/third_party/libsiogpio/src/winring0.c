// after a success CreateService(), Windows preserve the location to WinRing0x64.sys (or WinRing0x86.sys)
// as in what the cmd command "sc qc WINRING0_64_DRIVER_ID" ("sc qc WINRING0_32_DRIVER_ID") shows
// or the registry location "HKLM\SYSTEM\CurrentControlSet\Services\WINRING0_64_DRIVER_ID" (or "HKLM\SYSTEM\CurrentControlSet\Services\WINRING0_32_DRIVER_ID")
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <winioctl.h>
#include <stdio.h>

#include "../include/winring0.h"

#define WINRING0_32_DRIVER_ID L"WINRING0_32_DRIVER_ID"
#define WINRING0_32_DRIVER_FILE_NAME L"WinRing0x86.sys"
#define WINRING0_64_DRIVER_ID L"WINRING0_64_DRIVER_ID"
#define WINRING0_64_DRIVER_FILE_NAME L"WinRing0x64.sys"

#define WINRING0_IOCTL_CODE_READ_FROM_IO_PORT_BYTE CTL_CODE(40000, 0x833, METHOD_BUFFERED, FILE_READ_ACCESS)
#define WINRING0_IOCTL_CODE_WRITE_TO_IO_PORT_BYTE CTL_CODE(40000, 0x836, METHOD_BUFFERED, FILE_WRITE_ACCESS)

struct WinRing0_WriteToIOPortBuffer {
    ULONG ioport_num;
    union {
        ULONG long_data;
        USHORT short_data;
        UCHAR char_data;
    };
};

static WCHAR _global_winring0_driver_path[MAX_PATH] = { 0 };
static WCHAR _global_winring0_driver_file_name[MAX_PATH] = WINRING0_64_DRIVER_FILE_NAME;
static WCHAR _global_winring0_driver_id[MAX_PATH] = WINRING0_64_DRIVER_ID;
static DWORD _global_win32_last_error = 0;
static SC_HANDLE _global_service_manager_handle = NULL;
static HANDLE _global_winring0_driver_handle = INVALID_HANDLE_VALUE;

static void _close_winring0_device() {
    if (_global_winring0_driver_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(_global_winring0_driver_handle);
        _global_winring0_driver_handle = INVALID_HANDLE_VALUE;
    }
}

static void _close_winring0_service_manager() {
    if (_global_service_manager_handle != NULL) {
        CloseServiceHandle(_global_service_manager_handle);
        _global_service_manager_handle = NULL;
    }
}

static bool _wait_winring0_service_state(
    SC_HANDLE service_handle,
    DWORD desired_state,
    DWORD timeout_ms
) {
    SERVICE_STATUS service_status;
    DWORD elapsed_ms = 0;
    while (elapsed_ms <= timeout_ms) {
        if (!QueryServiceStatus(service_handle, &service_status)) {
            _global_win32_last_error = GetLastError();
            return false;
        }
        if (service_status.dwCurrentState == desired_state) {
            return true;
        }
        Sleep(50);
        elapsed_ms += 50;
    }
    return false;
}

static bool _stop_winring0_driver() {
    SC_HANDLE service_handle = NULL;
    bool ret_bool = false;
    DWORD error_code = ERROR_SUCCESS;
    SERVICE_STATUS service_status;

    if (_global_service_manager_handle == NULL) {
        return false;
    }

    service_handle = OpenServiceW(
        _global_service_manager_handle,
        _global_winring0_driver_id,
        SERVICE_STOP | SERVICE_QUERY_STATUS
    );
    if (service_handle == NULL) {
        _global_win32_last_error = GetLastError();
        return _global_win32_last_error == ERROR_SERVICE_DOES_NOT_EXIST;
    }

    if (!QueryServiceStatus(service_handle, &service_status)) {
        _global_win32_last_error = GetLastError();
        CloseServiceHandle(service_handle);
        return false;
    }
    if (service_status.dwCurrentState == SERVICE_STOPPED) {
        CloseServiceHandle(service_handle);
        return true;
    }

    if (!ControlService(
            service_handle,
            SERVICE_CONTROL_STOP,
            &service_status
        )) {
        error_code = GetLastError();
        if (error_code == ERROR_SERVICE_NOT_ACTIVE) {
            CloseServiceHandle(service_handle);
            return true;
        }
        if (error_code != ERROR_SERVICE_CANNOT_ACCEPT_CTRL
                && error_code != ERROR_SERVICE_REQUEST_TIMEOUT) {
            _global_win32_last_error = error_code;
            CloseServiceHandle(service_handle);
            ret_bool = false;
            return ret_bool;
        }
    }

    ret_bool = _wait_winring0_service_state(
        service_handle,
        SERVICE_STOPPED,
        5000
    );
    CloseServiceHandle(service_handle);
    return ret_bool;
}

static bool _delete_winring0_driver() {
    SC_HANDLE service_handle = NULL;
    BOOL win32_ret = FALSE;
    DWORD error_code = ERROR_SUCCESS;

    if (_global_service_manager_handle == NULL) {
        return false;
    }

    service_handle = OpenServiceW(
        _global_service_manager_handle,
        _global_winring0_driver_id,
        DELETE | SERVICE_QUERY_STATUS
    );
    if (service_handle == NULL) {
        _global_win32_last_error = GetLastError();
        return _global_win32_last_error == ERROR_SERVICE_DOES_NOT_EXIST
            || _global_win32_last_error == ERROR_SERVICE_MARKED_FOR_DELETE;
    }

    win32_ret = DeleteService(service_handle);
    if (!win32_ret) {
        error_code = GetLastError();
        _global_win32_last_error = error_code;
    }
    CloseServiceHandle(service_handle);
    return win32_ret
        || error_code == ERROR_SERVICE_DOES_NOT_EXIST
        || error_code == ERROR_SERVICE_MARKED_FOR_DELETE;
}

static void _cleanup_failed_winring0_init() {
    _close_winring0_device();
    _stop_winring0_driver();
    _delete_winring0_driver();
    _close_winring0_service_manager();
}

static bool _load_wiring0_driver() {
    SC_HANDLE service_handle = NULL;
    BOOL win32_ret = FALSE;
    bool ret = false;
    service_handle = CreateServiceW(
        _global_service_manager_handle,
        _global_winring0_driver_id,
        _global_winring0_driver_id,
        SERVICE_ALL_ACCESS,
        SERVICE_KERNEL_DRIVER,
        SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL,
        _global_winring0_driver_path,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL
    );
    if (service_handle == NULL) {
        _global_win32_last_error = GetLastError();
        if (_global_win32_last_error == ERROR_SERVICE_EXISTS) {
            if (!_stop_winring0_driver()) {
                return false;
            }
            service_handle = OpenServiceW(
                _global_service_manager_handle,
                _global_winring0_driver_id,
                SERVICE_CHANGE_CONFIG | SERVICE_QUERY_STATUS
            );
            if (service_handle == NULL) {
                _global_win32_last_error = GetLastError();
                return false;
            }
            win32_ret = ChangeServiceConfigW(
                service_handle,
                SERVICE_NO_CHANGE,
                SERVICE_NO_CHANGE,
                SERVICE_NO_CHANGE,
                _global_winring0_driver_path,
                NULL,
                NULL,
                NULL,
                NULL,
                NULL,
                NULL
            );
            if (!win32_ret) {
                _global_win32_last_error = GetLastError();
            }
            CloseServiceHandle(service_handle);
            ret = win32_ret ? true : false;
        }
        else {
            ret = false;
        }
    }
    else {
        ret = true;
        CloseServiceHandle(service_handle);
    }
    return ret;
}

static bool _start_winring0_driver() {
    SC_HANDLE service_handle = NULL;
    BOOL win32_ret = FALSE;
    bool ret = false;
    service_handle = OpenServiceW(
        _global_service_manager_handle,
        _global_winring0_driver_id,
        SERVICE_ALL_ACCESS
    );
    if (service_handle != NULL) {
        win32_ret = StartServiceW(
            service_handle,
            0,
            NULL
        );
        if (win32_ret) {
            ret = true;
        }
        else {
            _global_win32_last_error = GetLastError();
            if (_global_win32_last_error == ERROR_SERVICE_ALREADY_RUNNING) {
                ret = true;
            }
            else {
            }
        }
        CloseServiceHandle(service_handle);
    }
    else {
        _global_win32_last_error = GetLastError();
        ret = false;
    }
    return ret;
}

bool winring0_Init() {
    if (_global_winring0_driver_handle != INVALID_HANDLE_VALUE) {
        return true;
    }
#ifndef _WIN64
    BOOL is_wow64 = FALSE;
    IsWow64Process(
        GetCurrentProcess(),
        &is_wow64
    );
    if (is_wow64) {
        // 32-bit process running on 64-bit Windows
    }
    else {
        // 32-bit process running on 32-bit Windows
        wcscpy(_global_winring0_driver_file_name, WINRING0_32_DRIVER_FILE_NAME);
        wcscpy(_global_winring0_driver_id, WINRING0_32_DRIVER_ID);
    }
#endif
    WCHAR winring0_driver_dir[MAX_PATH] = { 0 };
    WCHAR* winring0_driver_dir_slash_ptr = NULL;
    GetModuleFileNameW(
        NULL,
        winring0_driver_dir,
        MAX_PATH
    );
    winring0_driver_dir_slash_ptr = wcsrchr(winring0_driver_dir, L'\\');
    if (winring0_driver_dir_slash_ptr != NULL) {
        *winring0_driver_dir_slash_ptr = L'\0';
    }
    wsprintfW(
        _global_winring0_driver_path,
        L"%s\\%s",
        winring0_driver_dir,
        _global_winring0_driver_file_name
    );
    HANDLE tmp_handle = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATA tmp_win32_find_data;
    tmp_handle = FindFirstFileW(_global_winring0_driver_path, &tmp_win32_find_data);
    if (tmp_handle != INVALID_HANDLE_VALUE) {
        FindClose(tmp_handle);
    }
    else {
        // driver file (WinRing0x64.sys or WinRing0x86.sys) not found under the same dir with the .exe
        return false;
    }
    _global_service_manager_handle = OpenSCManagerW(
        NULL, // lpMachineName
        NULL, // lpDatabaseName
        SC_MANAGER_ALL_ACCESS
    );
    if (_global_service_manager_handle == NULL) {
        _global_win32_last_error = GetLastError();
        if (_global_win32_last_error == ERROR_ACCESS_DENIED) {
            // it takes administrator privilege
        }
        return false;
    }
    if (!_load_wiring0_driver()) {
        _cleanup_failed_winring0_init();
        return false;
    }
    //_stop_winring0_driver();
    if (!_start_winring0_driver()) {
        _cleanup_failed_winring0_init();
        return false;
    }
    for (int attempt = 0; attempt < 20; ++attempt) {
        _global_winring0_driver_handle = CreateFileW(
            L"\\\\.\\WinRing0_1_2_0",
            GENERIC_READ | GENERIC_WRITE,
            0,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
        if (_global_winring0_driver_handle != INVALID_HANDLE_VALUE) {
            break;
        }
        Sleep(50);
    }
    if (_global_winring0_driver_handle == INVALID_HANDLE_VALUE) {
        _global_win32_last_error = GetLastError();
        _cleanup_failed_winring0_init();
        return false;
    }
    return true;
}

void winring0_Deinit() {
    _close_winring0_device();
    if (_global_service_manager_handle != NULL) {
        _stop_winring0_driver();
        _delete_winring0_driver();
        _close_winring0_service_manager();
    }
}

void winring0_WriteToIoPortByte(uint16_t port, uint8_t value) {
    if (_global_winring0_driver_handle == INVALID_HANDLE_VALUE) {
        return;
    }
    struct WinRing0_WriteToIOPortBuffer buf = { 0 };
    DWORD buf_size = 0;
    DWORD ioctl_returned_size = 0;
    BOOL ioctl_result = FALSE;
    buf.ioport_num = port;
    buf.char_data = value;
    buf_size = offsetof(struct WinRing0_WriteToIOPortBuffer, char_data) + sizeof(buf.char_data);
    ioctl_result = DeviceIoControl(
        _global_winring0_driver_handle,
        WINRING0_IOCTL_CODE_WRITE_TO_IO_PORT_BYTE,
        &buf,
        buf_size,
        NULL,
        0,
        &ioctl_returned_size,
        NULL
    );
}

uint8_t winring0_ReadFromIOPortByte(uint16_t port) {
    if (_global_winring0_driver_handle == INVALID_HANDLE_VALUE) {
        return 0;
    }
    uint8_t retval = 0;
    BOOL ioctl_result = FALSE;
    WORD value = 0;
    DWORD ioctl_returned_size = 0;
    ioctl_result = DeviceIoControl(
        _global_winring0_driver_handle,
        WINRING0_IOCTL_CODE_READ_FROM_IO_PORT_BYTE,
        &port,
        sizeof(port),
        &value,
        sizeof(value),
        &ioctl_returned_size,
        NULL
    );
    retval = value & 0xFF;
    return retval;
}
