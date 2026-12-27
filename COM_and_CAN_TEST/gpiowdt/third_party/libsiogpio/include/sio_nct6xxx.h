#ifndef __sio_nct6xxx_h
#define __sio_nct6xxx_h

#include "sio_common.h"

#ifdef __cplusplus
#include <cstdint>
#else
#include <stdint.h>
#include <stdbool.h>
#endif

#define SIO_CHIP_ID_NCT6122 0xD2A3
#define SIO_CHIP_ID_NCT6126 0xD283
#define SIO_CHIP_ID_NCT6797 0xD451

#ifdef __cplusplus
extern "C" {
#endif
    extern void nct6xxx_enter_mb_pnp_mode(uint16_t index_ioport);
    extern void nct6xxx_exit_mb_pnp_mode();
    extern uint16_t nct6xxx_read_chip_id();
    extern void nct6xxx_select_logical_device(uint8_t logical_device_num);
    extern uint8_t nct6xxx_read_selected_logical_device();
    extern uint16_t nct6xxx_read_gpio_base_address();
    extern void nct6xxx_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out);
    extern uint8_t nct6xxx_get_gpio_pin_level(uint8_t gpio_pin_num);
    extern void nct6xxx_set_gpio_pin_level(uint8_t gpio_pin_num, uint8_t high_or_low);
    extern void nct6xxx_watchdog_set_timeout(uint8_t timeout);
    extern void nct6xxx_watchdog_start_timer();
    extern void nct6xxx_watchdog_stop_timer();
    extern void nct6xxx_watchdog_refresh_timer();
#ifdef __cplusplus
}
#endif

#endif // __sio_nct6xxx_h
