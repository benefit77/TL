#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef WM_APP
#define WM_APP 0x8000
#endif

#define IDC_PORT_COMBO 101
#define IDC_TIMEOUT_EDIT 102
#define IDC_REFRESH_BUTTON 103
#define IDC_TEST_SELECTED_BUTTON 104
#define IDC_TEST_ALL_BUTTON 105
#define IDC_LOG_EDIT 106
#define IDC_STATUS_STATIC 107

#define WM_XP_LOG (WM_APP + 1)
#define WM_XP_DONE (WM_APP + 2)

#define MAX_SERIAL_PORTS 64
#define MAX_PORT_NAME 32

typedef struct TestJob {
    char ports[MAX_SERIAL_PORTS][MAX_PORT_NAME];
    int port_count;
    int timeout_ms;
} TestJob;

static HWND g_main_window = NULL;
static HWND g_port_combo = NULL;
static HWND g_timeout_edit = NULL;
static HWND g_refresh_button = NULL;
static HWND g_test_selected_button = NULL;
static HWND g_test_all_button = NULL;
static HWND g_log_edit = NULL;
static HWND g_status_static = NULL;
static HFONT g_log_font = NULL;

static HANDLE g_worker_thread = NULL;
static volatile LONG g_running = 0;
static volatile LONG g_cancel_requested = 0;

static char *duplicate_string(const char *text)
{
    size_t length;
    char *copy;

    if (!text) {
        return NULL;
    }
    length = strlen(text);
    copy = (char *)malloc(length + 1);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, text, length + 1);
    return copy;
}

static void post_log(const char *format, ...)
{
    char buffer[1024];
    va_list arguments;
    char *copy;

    va_start(arguments, format);
    vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    buffer[sizeof(buffer) - 1] = '\0';

    copy = duplicate_string(buffer);
    if (copy && g_main_window) {
        if (!PostMessageA(g_main_window, WM_XP_LOG, 0, (LPARAM)copy)) {
            free(copy);
        }
    } else {
        free(copy);
    }
}

static void append_log_line(const char *line)
{
    int length;

    if (!g_log_edit || !line) {
        return;
    }
    length = GetWindowTextLengthA(g_log_edit);
    SendMessageA(g_log_edit, EM_SETSEL, (WPARAM)length, (LPARAM)length);
    SendMessageA(g_log_edit, EM_REPLACESEL, FALSE, (LPARAM)line);
}

static int ascii_equals_ignore_case(const char *left, const char *right)
{
    while (*left && *right) {
        if (tolower((unsigned char)*left) != tolower((unsigned char)*right)) {
            return 0;
        }
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

static void trim_port_name(const char *input, char *output, size_t output_size)
{
    const char *start = input;
    const char *end;
    size_t index = 0;

    if (output_size == 0) {
        return;
    }
    while (*start && isspace((unsigned char)*start)) {
        ++start;
    }
    if (strncmp(start, "\\\\.\\", 4) == 0) {
        start += 4;
    }
    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) {
        --end;
    }
    while (start < end && index + 1 < output_size) {
        output[index++] = (char)toupper((unsigned char)*start++);
    }
    output[index] = '\0';
}

static void format_windows_error(DWORD error_code, char *output, size_t output_size)
{
    char *message = NULL;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER
            | FORMAT_MESSAGE_FROM_SYSTEM
            | FORMAT_MESSAGE_IGNORE_INSERTS;

    if (output_size == 0) {
        return;
    }
    output[0] = '\0';
    if (FormatMessageA(flags, NULL, error_code, 0,
                       (LPSTR)&message, 0, NULL) && message) {
        size_t length = strlen(message);
        while (length > 0
               && (message[length - 1] == '\r'
                   || message[length - 1] == '\n'
                   || message[length - 1] == ' ')) {
            message[--length] = '\0';
        }
        lstrcpynA(output, message, (int)output_size);
        LocalFree(message);
    }
    if (output[0] == '\0') {
        snprintf(output, output_size, "Windows error %lu",
                 (unsigned long)error_code);
    }
}

static void add_port(TestJob *job, const char *port_name)
{
    char normalized[MAX_PORT_NAME];
    int index;

    if (!job || job->port_count >= MAX_SERIAL_PORTS) {
        return;
    }
    trim_port_name(port_name, normalized, sizeof(normalized));
    if (normalized[0] == '\0') {
        return;
    }
    for (index = 0; index < job->port_count; ++index) {
        if (ascii_equals_ignore_case(job->ports[index], normalized)) {
            return;
        }
    }
    lstrcpynA(job->ports[job->port_count],
              normalized,
              MAX_PORT_NAME);
    ++job->port_count;
}

static int enumerate_serial_ports(TestJob *job)
{
    HKEY key = NULL;
    DWORD index = 0;
    int fallback_index;
    int detected_count;

    if (!job) {
        return 0;
    }
    job->port_count = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                      "HARDWARE\\DEVICEMAP\\SERIALCOMM",
                      0,
                      KEY_READ,
                      &key) == ERROR_SUCCESS) {
        for (;;) {
            char value_name[256];
            DWORD value_name_size = (DWORD)sizeof(value_name);
            DWORD value_type = 0;
            unsigned char value_data[256];
            DWORD value_data_size = (DWORD)sizeof(value_data);
            LONG result;

            result = RegEnumValueA(key,
                                   index++,
                                   value_name,
                                   &value_name_size,
                                   NULL,
                                   &value_type,
                                   value_data,
                                   &value_data_size);
            if (result == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (result != ERROR_SUCCESS) {
                continue;
            }
            if ((value_type == REG_SZ || value_type == REG_EXPAND_SZ)
                    && value_data_size > 0) {
                value_data[sizeof(value_data) - 1] = '\0';
                add_port(job, (const char *)value_data);
            }
        }
        RegCloseKey(key);
    }

    detected_count = job->port_count;
    if (job->port_count == 0) {
        for (fallback_index = 1; fallback_index <= 32; ++fallback_index) {
            char port_name[MAX_PORT_NAME];
            snprintf(port_name, sizeof(port_name), "COM%d", fallback_index);
            add_port(job, port_name);
        }
    }
    return detected_count;
}

static void refresh_port_list(HWND window)
{
    TestJob ports;
    int index;
    int detected_count;
    char status[128];

    if (!g_port_combo) {
        return;
    }
    memset(&ports, 0, sizeof(ports));
    detected_count = enumerate_serial_ports(&ports);

    SendMessageA(g_port_combo, CB_RESETCONTENT, 0, 0);
    for (index = 0; index < ports.port_count; ++index) {
        SendMessageA(g_port_combo,
                     CB_ADDSTRING,
                     0,
                     (LPARAM)ports.ports[index]);
    }
    if (ports.port_count > 0) {
        SendMessageA(g_port_combo, CB_SETCURSEL, 0, 0);
        SetWindowTextA(g_port_combo, ports.ports[0]);
    } else {
        SetWindowTextA(g_port_combo, "COM1");
    }
    if (detected_count > 0) {
        snprintf(status, sizeof(status), "Detected %d serial port(s).",
                 detected_count);
    } else {
        snprintf(status, sizeof(status),
                 "No serial port detected; showing COM1-COM32.");
    }
    SetWindowTextA(g_status_static, status);
    (void)window;
}

static void set_test_controls_enabled(BOOL enabled)
{
    EnableWindow(g_port_combo, enabled);
    EnableWindow(g_timeout_edit, enabled);
    EnableWindow(g_refresh_button, enabled);
    EnableWindow(g_test_selected_button, enabled);
    EnableWindow(g_test_all_button, enabled);
}

static int wait_for_token(HANDLE port,
                          const char *token,
                          int timeout_ms,
                          char *error_text,
                          size_t error_text_size)
{
    char buffer[512];
    size_t used = 0;
    DWORD start_time = GetTickCount();

    buffer[0] = '\0';
    for (;;) {
        char chunk[128];
        DWORD received = 0;
        DWORD elapsed;

        if (InterlockedCompareExchange(&g_cancel_requested, 1, 1) != 0) {
            snprintf(error_text, error_text_size, "cancelled");
            return 0;
        }
        elapsed = GetTickCount() - start_time;
        if (elapsed >= (DWORD)timeout_ms) {
            snprintf(error_text,
                     error_text_size,
                     "timeout waiting for %s",
                     token);
            return 0;
        }
        if (!ReadFile(port, chunk, (DWORD)sizeof(chunk), &received, NULL)) {
            DWORD error_code = GetLastError();
            format_windows_error(error_code,
                                 error_text,
                                 error_text_size);
            return 0;
        }
        if (received == 0) {
            continue;
        }
        if (used + received > sizeof(buffer) - 1) {
            size_t keep = (sizeof(buffer) - 1) - received;
            if (keep > used) {
                keep = used;
            }
            memmove(buffer, buffer + used - keep, keep);
            used = keep;
        }
        memcpy(buffer + used, chunk, received);
        used += received;
        buffer[used] = '\0';
        if (strstr(buffer, token) != NULL) {
            return 1;
        }
    }
}

static int write_all(HANDLE port,
                     const char *data,
                     DWORD length,
                     char *error_text,
                     size_t error_text_size)
{
    DWORD total_written = 0;

    while (total_written < length) {
        DWORD written = 0;
        if (!WriteFile(port,
                       data + total_written,
                       length - total_written,
                       &written,
                       NULL)) {
            format_windows_error(GetLastError(),
                                 error_text,
                                 error_text_size);
            return 0;
        }
        if (written == 0) {
            snprintf(error_text, error_text_size, "serial write returned 0 bytes");
            return 0;
        }
        total_written += written;
    }
    return 1;
}

static int test_serial_port(const char *raw_port_name, int timeout_ms)
{
    char port_name[MAX_PORT_NAME];
    char device_name[64];
    char error_text[256];
    HANDLE port = INVALID_HANDLE_VALUE;
    DCB dcb;
    COMMTIMEOUTS timeouts;
    int passed = 0;

    trim_port_name(raw_port_name, port_name, sizeof(port_name));
    if (port_name[0] == '\0') {
        post_log("[FAIL] Empty COM port name.\r\n");
        return 0;
    }
    snprintf(device_name, sizeof(device_name), "\\\\.\\%s", port_name);
    post_log("[TEST] %s (115200 8-N-1, timeout %d ms)\r\n",
             port_name, timeout_ms);

    port = CreateFileA(device_name,
                       GENERIC_READ | GENERIC_WRITE,
                       0,
                       NULL,
                       OPEN_EXISTING,
                       0,
                       NULL);
    if (port == INVALID_HANDLE_VALUE) {
        format_windows_error(GetLastError(), error_text, sizeof(error_text));
        post_log("[FAIL] %s: open failed - %s\r\n", port_name, error_text);
        return 0;
    }

    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(port, &dcb)) {
        format_windows_error(GetLastError(), error_text, sizeof(error_text));
        post_log("[FAIL] %s: GetCommState failed - %s\r\n",
                 port_name, error_text);
        goto cleanup;
    }
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fTXContinueOnXoff = TRUE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fErrorChar = FALSE;
    dcb.fNull = FALSE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(port, &dcb)) {
        format_windows_error(GetLastError(), error_text, sizeof(error_text));
        post_log("[FAIL] %s: SetCommState failed - %s\r\n",
                 port_name, error_text);
        goto cleanup;
    }

    memset(&timeouts, 0, sizeof(timeouts));
    timeouts.ReadIntervalTimeout = 20;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 200;
    if (!SetCommTimeouts(port, &timeouts)) {
        format_windows_error(GetLastError(), error_text, sizeof(error_text));
        post_log("[FAIL] %s: SetCommTimeouts failed - %s\r\n",
                 port_name, error_text);
        goto cleanup;
    }
    SetupComm(port, 4096, 4096);
    PurgeComm(port, PURGE_RXCLEAR | PURGE_TXCLEAR);

    if (!wait_for_token(port,
                        "ready",
                        timeout_ms,
                        error_text,
                        sizeof(error_text))) {
        post_log("[FAIL] %s: %s\r\n", port_name, error_text);
        goto cleanup;
    }
    post_log("  [OK] received ready\r\n");

    if (!write_all(port, "YES\r\n", 5, error_text, sizeof(error_text))
            || !wait_for_token(port,
                               "OK1",
                               timeout_ms,
                               error_text,
                               sizeof(error_text))) {
        post_log("[FAIL] %s: after YES - %s\r\n", port_name, error_text);
        goto cleanup;
    }
    post_log("  [OK] received OK1\r\n");

    if (!write_all(port, "OK2\r\n", 5, error_text, sizeof(error_text))
            || !wait_for_token(port,
                               "OK3",
                               timeout_ms,
                               error_text,
                               sizeof(error_text))) {
        post_log("[FAIL] %s: after OK2 - %s\r\n", port_name, error_text);
        goto cleanup;
    }
    post_log("  [OK] received OK3\r\n");
    post_log("[PASS] %s serial test passed.\r\n", port_name);
    passed = 1;

cleanup:
    CloseHandle(port);
    return passed;
}

static void free_job(TestJob *job)
{
    free(job);
}

static DWORD WINAPI test_worker(LPVOID parameter)
{
    TestJob *job = (TestJob *)parameter;
    int index;
    int passed = 0;
    int processed = 0;

    if (!job) {
        return 0;
    }
    post_log("\r\nSerial port handshake test started.\r\n");
    for (index = 0; index < job->port_count; ++index) {
        if (InterlockedCompareExchange(&g_cancel_requested, 1, 1) != 0) {
            post_log("Test cancelled by user.\r\n");
            break;
        }
        if (test_serial_port(job->ports[index], job->timeout_ms)) {
            ++passed;
        }
        ++processed;
    }
    post_log("\r\nSummary: %d/%d serial port(s) passed.\r\n",
             passed, processed);
    if (g_main_window) {
        PostMessageA(g_main_window,
                     WM_XP_DONE,
                     (WPARAM)passed,
                     (LPARAM)processed);
    }
    free_job(job);
    return 0;
}

static void start_test_job(TestJob *job)
{
    char header[160];

    if (!job) {
        return;
    }
    if (job->port_count <= 0) {
        free_job(job);
        MessageBoxA(g_main_window,
                    "No COM port selected.",
                    "Serial Test",
                    MB_OK | MB_ICONWARNING);
        return;
    }
    InterlockedExchange(&g_cancel_requested, 0);
    InterlockedExchange(&g_running, 1);
    set_test_controls_enabled(FALSE);
    snprintf(header,
             sizeof(header),
             "\r\n----------------------------------------\r\n");
    append_log_line(header);

    g_worker_thread = CreateThread(NULL,
                                   0,
                                   test_worker,
                                   job,
                                   0,
                                   NULL);
    if (!g_worker_thread) {
        char error_text[256];
        format_windows_error(GetLastError(), error_text, sizeof(error_text));
        free_job(job);
        InterlockedExchange(&g_running, 0);
        set_test_controls_enabled(TRUE);
        MessageBoxA(g_main_window,
                    error_text,
                    "Unable to start serial test",
                    MB_OK | MB_ICONERROR);
    }
}

static int parse_timeout(int *timeout_ms)
{
    char text[64];
    char *end = NULL;
    long value;

    GetWindowTextA(g_timeout_edit, text, (int)sizeof(text));
    value = strtol(text, &end, 10);
    while (end && *end && isspace((unsigned char)*end)) {
        ++end;
    }
    if (!end || *end != '\0' || value < 100 || value > 5000) {
        MessageBoxA(g_main_window,
                    "Timeout must be between 100 and 5000 ms.",
                    "Invalid timeout",
                    MB_OK | MB_ICONWARNING);
        SetFocus(g_timeout_edit);
        return 0;
    }
    *timeout_ms = (int)value;
    return 1;
}

static TestJob *create_selected_job(void)
{
    char raw_port_name[128];
    char port_name[MAX_PORT_NAME];
    TestJob *job;

    GetWindowTextA(g_port_combo, raw_port_name, (int)sizeof(raw_port_name));
    trim_port_name(raw_port_name, port_name, sizeof(port_name));
    job = (TestJob *)calloc(1, sizeof(TestJob));
    if (!job) {
        return NULL;
    }
    if (!parse_timeout(&job->timeout_ms)) {
        free_job(job);
        return NULL;
    }
    add_port(job, port_name);
    return job;
}

static TestJob *create_all_job(void)
{
    TestJob *job;
    int count;
    int index;
    int timeout_ms;

    if (!parse_timeout(&timeout_ms)) {
        return NULL;
    }
    job = (TestJob *)calloc(1, sizeof(TestJob));
    if (!job) {
        return NULL;
    }
    job->timeout_ms = timeout_ms;

    count = (int)SendMessageA(g_port_combo, CB_GETCOUNT, 0, 0);
    for (index = 0; index < count && index < MAX_SERIAL_PORTS; ++index) {
        int length = (int)SendMessageA(g_port_combo,
                                       CB_GETLBTEXTLEN,
                                       (WPARAM)index,
                                       0);
        if (length > 0 && length < MAX_PORT_NAME * 4) {
            char item[128];
            if ((int)SendMessageA(g_port_combo,
                                  CB_GETLBTEXT,
                                  (WPARAM)index,
                                  (LPARAM)item) != CB_ERR) {
                add_port(job, item);
            }
        }
    }
    if (job->port_count == 0) {
        enumerate_serial_ports(job);
    }
    return job;
}

static void cancel_worker_thread(void)
{
    if (InterlockedCompareExchange(&g_running, 1, 1) != 0) {
        InterlockedExchange(&g_cancel_requested, 1);
        if (g_worker_thread) {
            WaitForSingleObject(g_worker_thread, 3000);
        }
    }
    if (g_worker_thread) {
        CloseHandle(g_worker_thread);
        g_worker_thread = NULL;
    }
    InterlockedExchange(&g_running, 0);
}

static LRESULT CALLBACK window_proc(HWND window,
                                    UINT message,
                                    WPARAM wparam,
                                    LPARAM lparam)
{
    switch (message) {
    case WM_CREATE: {
        HWND label;
        HFONT gui_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        label = CreateWindowExA(0, "STATIC", "Port:",
                                WS_CHILD | WS_VISIBLE,
                                12, 17, 40, 20,
                                window, NULL, NULL, NULL);
        SendMessageA(label, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_port_combo = CreateWindowExA(
                    WS_EX_CLIENTEDGE,
                    "COMBOBOX",
                    "",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP
                    | CBS_DROPDOWN | WS_VSCROLL,
                    55, 12, 175, 200,
                    window,
                    (HMENU)IDC_PORT_COMBO,
                    NULL,
                    NULL);
        SendMessageA(g_port_combo, WM_SETFONT, (WPARAM)gui_font, TRUE);

        label = CreateWindowExA(0, "STATIC", "Timeout (ms):",
                                WS_CHILD | WS_VISIBLE,
                                242, 17, 90, 20,
                                window, NULL, NULL, NULL);
        SendMessageA(label, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_timeout_edit = CreateWindowExA(
                    WS_EX_CLIENTEDGE,
                    "EDIT",
                    "500",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP
                    | ES_AUTOHSCROLL | ES_NUMBER,
                    338, 12, 55, 22,
                    window,
                    (HMENU)IDC_TIMEOUT_EDIT,
                    NULL,
                    NULL);
        SendMessageA(g_timeout_edit, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_refresh_button = CreateWindowExA(
                    0, "BUTTON", "Refresh",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    405, 10, 75, 27,
                    window,
                    (HMENU)IDC_REFRESH_BUTTON,
                    NULL,
                    NULL);
        SendMessageA(g_refresh_button, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_test_selected_button = CreateWindowExA(
                    0, "BUTTON", "Test Selected",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                    490, 10, 105, 27,
                    window,
                    (HMENU)IDC_TEST_SELECTED_BUTTON,
                    NULL,
                    NULL);
        SendMessageA(g_test_selected_button,
                     WM_SETFONT,
                     (WPARAM)gui_font,
                     TRUE);

        g_test_all_button = CreateWindowExA(
                    0, "BUTTON", "Test All",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    605, 10, 80, 27,
                    window,
                    (HMENU)IDC_TEST_ALL_BUTTON,
                    NULL,
                    NULL);
        SendMessageA(g_test_all_button, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_status_static = CreateWindowExA(
                    0, "STATIC", "Ready.",
                    WS_CHILD | WS_VISIBLE | SS_LEFT,
                    12, 52, 650, 20,
                    window,
                    (HMENU)IDC_STATUS_STATIC,
                    NULL,
                    NULL);
        SendMessageA(g_status_static, WM_SETFONT, (WPARAM)gui_font, TRUE);

        g_log_edit = CreateWindowExA(
                    0,
                    "EDIT",
                    "",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL
                    | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                    12, 78, 680, 330,
                    window,
                    (HMENU)IDC_LOG_EDIT,
                    NULL,
                    NULL);
        g_log_font = CreateFontA(
                    -12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                    FIXED_PITCH | FF_MODERN, "Courier New");
        SendMessageA(g_log_edit,
                     WM_SETFONT,
                     (WPARAM)(g_log_font ? g_log_font : gui_font),
                     TRUE);

        refresh_port_list(window);
        SetFocus(g_port_combo);
        return 0;
    }

    case WM_SIZE: {
        RECT client;
        int width;
        int height;

        GetClientRect(window, &client);
        width = client.right - client.left;
        height = client.bottom - client.top;
        MoveWindow(g_status_static,
                   12, 52, width - 24, 20, TRUE);
        MoveWindow(g_log_edit,
                   12, 78,
                   width - 24 > 100 ? width - 24 : 100,
                   height - 90 > 80 ? height - 90 : 80,
                   TRUE);
        return 0;
    }

    case WM_GETMINMAXINFO: {
        MINMAXINFO *info = (MINMAXINFO *)lparam;
        info->ptMinTrackSize.x = 700;
        info->ptMinTrackSize.y = 420;
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case IDC_REFRESH_BUTTON:
            if (InterlockedCompareExchange(&g_running, 1, 1) == 0) {
                refresh_port_list(window);
            }
            return 0;

        case IDC_TEST_SELECTED_BUTTON:
            if (InterlockedCompareExchange(&g_running, 1, 1) == 0) {
                start_test_job(create_selected_job());
            }
            return 0;

        case IDC_TEST_ALL_BUTTON:
            if (InterlockedCompareExchange(&g_running, 1, 1) == 0) {
                start_test_job(create_all_job());
            }
            return 0;
        default:
            break;
        }
        break;

    case WM_XP_LOG:
        if (lparam) {
            append_log_line((const char *)lparam);
            free((void *)lparam);
        }
        return 0;

    case WM_XP_DONE: {
        char status[128];
        if (g_worker_thread) {
            CloseHandle(g_worker_thread);
            g_worker_thread = NULL;
        }
        InterlockedExchange(&g_running, 0);
        set_test_controls_enabled(TRUE);
        snprintf(status,
                 sizeof(status),
                 "Completed: %lu/%lu port(s) passed.",
                 (unsigned long)wparam,
                 (unsigned long)lparam);
        SetWindowTextA(g_status_static, status);
        return 0;
    }

    case WM_CLOSE:
        cancel_worker_thread();
        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        cancel_worker_thread();
        if (g_log_font) {
            DeleteObject(g_log_font);
            g_log_font = NULL;
        }
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

int WINAPI WinMain(HINSTANCE instance,
                   HINSTANCE previous_instance,
                   LPSTR command_line,
                   int show_command)
{
    WNDCLASSA window_class;
    MSG message;
    HWND window;
    ACCEL accelerators[1];
    HACCEL accelerator_table = NULL;

    (void)previous_instance;
    (void)command_line;

    memset(&window_class, 0, sizeof(window_class));
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    window_class.lpszClassName = "COMAndRJ45TestXpWindow";
    if (!RegisterClassA(&window_class)) {
        return 1;
    }

    window = CreateWindowExA(
                0,
                window_class.lpszClassName,
                "COM_and_RJ45_TEST XP - Serial Port Test",
                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                CW_USEDEFAULT,
                CW_USEDEFAULT,
                740,
                470,
                NULL,
                NULL,
                instance,
                NULL);
    if (!window) {
        return 1;
    }
    g_main_window = window;
    ShowWindow(window, show_command);
    UpdateWindow(window);

    memset(accelerators, 0, sizeof(accelerators));
    accelerators[0].fVirt = FVIRTKEY;
    accelerators[0].key = VK_RETURN;
    accelerators[0].cmd = IDC_TEST_SELECTED_BUTTON;
    accelerator_table = CreateAcceleratorTableA(accelerators, 1);

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        if (!accelerator_table
                || !TranslateAcceleratorA(window,
                                          accelerator_table,
                                          &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    if (accelerator_table) {
        DestroyAcceleratorTable(accelerator_table);
    }
    return (int)message.wParam;
}
