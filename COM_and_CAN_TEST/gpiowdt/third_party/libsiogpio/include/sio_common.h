#ifndef __sio_common_h
#define __sio_common_h

#define SIO_INVALID_INDEX_IOPORT 0x00
#define SIO_INDEX_IOPORT_0x2E 0x2E
#define SIO_DATA_IOPORT_0x2F  0x2F
#define SIO_INDEX_IOPORT_0x4E 0x4E
#define SIO_DATA_IOPORT_0x4F  0x4F

#define SIO_INVALID_CHIP_ID 0x0000
#define SIO_INVALID_GPIO_BASE_ADDRESS 0x0000

#ifdef __cplusplus
    #include <cstdint>
#else
    #include <stdint.h>
    #include <stdbool.h>
#endif

#ifdef _WIN32
    #include "winring0.h"
    #define LIBSIOGPIO_INB(ioport) winring0_ReadFromIOPortByte(ioport)
    #define LIBSIOGPIO_OUTB(ioport, value) winring0_WriteToIoPortByte(ioport, value)
#else
    #include <sys/io.h>
    #define LIBSIOGPIO_INB(ioport) inb(ioport)
    #define LIBSIOGPIO_OUTB(ioport, value) outb(value, ioport)
#endif

#ifdef __cplusplus
extern "C" {
#endif
    extern uint16_t _global_sio_index_ioport;
    extern uint16_t _global_sio_data_ioport;
    extern bool _global_sio_mb_pnp_mode_entered;
    extern uint16_t _global_sio_chip_id;
    extern uint16_t _global_sio_gpio_base_address;
    extern uint8_t _global_sio_watchdog_timeout;

    extern uint8_t sio_read_register(uint8_t regnum);
    extern void sio_write_register(uint8_t regnum, uint8_t regval);

    extern bool sio_enter_mb_pnp_mode();
    extern void sio_exit_mb_pnp_mode();

    extern uint16_t sio_read_chip_id();

    extern void sio_select_logical_device(uint8_t logical_device_num);

    extern uint16_t sio_read_gpio_base_address();
    // this function has rendered to be redundant, given that the IO direction is basically fixed by BIOS
    //extern void sio_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out);
    extern uint8_t sio_get_gpio_pin_level(uint8_t gpio_pin_num);
    extern void sio_set_gpio_pin_level(uint8_t gpio_pin_num, uint8_t level);

    extern void sio_watchdog_set_timeout(uint8_t timeout);
    extern void sio_watchdog_start_timer();
    extern void sio_watchdog_stop_timer();
    extern void sio_watchdog_refresh_timer();
#ifdef __cplusplus
}
#endif

#endif // __sio_common_h
