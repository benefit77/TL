#ifndef __sio_it8xxx_h
#define __sio_it8xxx_h

#include "sio_common.h"

#ifdef __cplusplus
#include <cstdint>
#else
#include <stdint.h>
#include <stdbool.h>
#endif // __cplusplus

#define SIO_CHIP_ID_IT8728 0x8728
#define SIO_CHIP_ID_IT8786 0x8786

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus
    extern void it8xxx_enter_mb_pnp_mode(uint16_t index_ioport);
    extern void it8xxx_exit_mb_pnp_mode();

    extern uint16_t it8xxx_read_chip_id();

    extern void it8xxx_select_logical_device(uint8_t logical_device_num);
    extern uint8_t it8xxx_read_selected_logical_device();

    extern uint16_t it8xxx_read_gpio_base_address();
    extern void it8xxx_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out);
    extern uint8_t it8xxx_get_gpio_pin_level(uint8_t gpio_pin_num);
    extern void it8xxx_set_gpio_pin_level(uint8_t gpio_pin_num, uint8_t high_or_low);

    extern void it8xxx_watchdog_set_timeout(uint8_t timeout);
    extern void it8xxx_watchdog_start_timer();
    extern void it8xxx_watchdog_stop_timer();
    extern void it8xxx_watchdog_refresh_timer();

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __sio_it8xxx_h
