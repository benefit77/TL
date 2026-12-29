#include "../include/libsiogpio.h"
#include "../include/sio_common.h"
#include "../include/libsiogpio_internal.h"

#ifdef _DEBUG
    // for snprintf()
    #include <stdio.h>
#endif

#ifdef _WIN32

#else
    #include <sys/io.h>
    #include <string.h>
    #include <errno.h>
    #include <stdio.h>
#endif

static bool _global_libsiogpio_inited = false;

bool libsiogpio_Init() {
    if (_global_libsiogpio_inited) {
        return true;
    }
    bool retval_bool = false;
    uint16_t gpio_base_addr = SIO_INVALID_GPIO_BASE_ADDRESS;
#ifdef _WIN32
    retval_bool = winring0_Init();
    if (!retval_bool) {
        LIBSIOGPIO_DBG_LOG("unable to init WinRing0");
        return false;
    }
#else // linux
    int retval_int = 0;
    retval_int = ioperm(SIO_INDEX_IOPORT_0x2E, 2, 1);
    if (retval_int == -1) {
        //printf("SIO_INDEX_IOPORT_2E %s\n", strerror(errno));
        return false;
    }
    retval_int = ioperm(SIO_INDEX_IOPORT_0x4E, 2, 1);
    if (retval_int == -1) {
        return false;
    }
#endif
    retval_bool = sio_enter_mb_pnp_mode();
    if (!retval_bool) {
        LIBSIOGPIO_DBG_LOG("failed to enter mb_pnp mode");
        return false;
    }
    gpio_base_addr = sio_read_gpio_base_address();
#ifdef _DEBUG
    char log_line[32] = { 0 };
    snprintf(log_line, sizeof(log_line), "gpio base addr: 0x%x", gpio_base_addr);
    LIBSIOGPIO_DBG_LOG(log_line);
#endif
    _global_libsiogpio_inited = true;
    return true;
}

void libsiogpio_Deinit() {
    if (!_global_libsiogpio_inited) {
#ifdef _WIN32
        winring0_Deinit();
#endif
        return;
    }
    sio_exit_mb_pnp_mode();
#ifdef _WIN32
    winring0_Deinit();
#else
    int retval_int = 0;
    retval_int = ioperm(SIO_INDEX_IOPORT_0x2E, 2, 0);
    retval_int = ioperm(SIO_INDEX_IOPORT_0x4E, 2, 0);
#endif
    _global_libsiogpio_inited = false;
}

void libsiogpio_GPIO_SetOutput(uint8_t arg_gpio_pin_num, uint8_t arg_level) {
    if (!_global_libsiogpio_inited) {
        return;
    }
    sio_set_gpio_pin_level(arg_gpio_pin_num, arg_level);
}

uint8_t libsiogpio_GPIO_GetInput(uint8_t arg_gpio_pin_num) {
    if (!_global_libsiogpio_inited) {
        return 0;
    }
    return sio_get_gpio_pin_level(arg_gpio_pin_num);
}

void libsiogpio_Watchdog_SetTimeout(uint8_t arg_timeout) {
    if (!_global_libsiogpio_inited) {
        return;
    }
    sio_watchdog_set_timeout(arg_timeout);
}

void libsiogpio_Watchdog_StartTimer() {
    if (!_global_libsiogpio_inited) {
        return;
    }
    sio_watchdog_start_timer();
}

void libsiogpio_Watchdog_StopTimer() {
    if (!_global_libsiogpio_inited) {
        return;
    }
    sio_watchdog_stop_timer();
}

void libsiogpio_Watchdog_RefreshTimer() {
    if (!_global_libsiogpio_inited) {
        return;
    }
    sio_watchdog_refresh_timer();
}

void libsiogpio_SetOperationalPeculiarity(libsiogpio_OperationalPeculiarity op_peculiarity) {
    _global_libsiogpio_operational_peculiarity = op_peculiarity;
}

#ifdef _DEBUG
void libsiogpio_Dbg_SetLogCallback(void (*cb_func)(char*)) {
    _global_libsiogpio_dbg_log_cb_func = cb_func;
}
#endif
