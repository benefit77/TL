#include "../include/libsiogpio_internal.h"
#include "../include/sio_it8xxx.h"

#ifdef _DEBUG
    #include <stdio.h>
#endif

// logical device number
#define IT8786_LDN_7_GPIO 0x07

#define IT8786_GLOBAL_REG_CONFIGURATION_CONTROL 0x02
#define IT8786_GLOBAL_REG_LOGICAL_DEVICE_NUMBER 0x07
#define IT8786_GLOBAL_REG_CHIP_ID_MSB 0x20
#define IT8786_GLOBAL_REG_CHIP_ID_LSB 0x21
#define IT8786_GLOBAL_REG_GPIO1_MULTIFUNCTION_PIN_SELECTION 0x25
#define IT8786_GLOBAL_REG_GPIO2_MULTIFUNCTION_PIN_SELECTION 0x26
#define IT8786_GLOBAL_REG_GPIO3_MULTIFUNCTION_PIN_SELECTION 0x27
#define IT8786_GLOBAL_REG_GPIO4_MULTIFUNCTION_PIN_SELECTION 0x28
#define IT8786_GLOBAL_REG_GPIO5_MULTIFUNCTION_PIN_SELECTION 0x29

#define IT8786_LD7_REG_SIMPLEIO_BASE_ADDRESS_MSB 0x62
#define IT8786_LD7_REG_SIMPLEIO_BASE_ADDRESS_LSB 0x63
#define IT8786_LD7_REG_WATCH_DOG_TIMER_CONTROL 0x71
#define IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION 0x72
#define IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB 0x73
#define IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB 0x74
// bit == 0 -> polarity non-inverting
// bit == 1 -> polarity inverting
#define IT8786_LD7_REG_GPIO1_POLARITY 0xB0
#define IT8786_LD7_REG_GPIO2_POLARITY 0xB1
#define IT8786_LD7_REG_GPIO3_POLARITY 0xB2
#define IT8786_LD7_REG_GPIO4_POLARITY 0xB3
#define IT8786_LD7_REG_GPIO5_POLARITY 0xB4
// bit == 0 -> disable internal pull-up
// bit == 1 -> enable internal pull-up
#define IT8786_LD7_REG_GPIO1_INTERNAL_PULLUP_ENABLE 0xB8
#define IT8786_LD7_REG_GPIO2_INTERNAL_PULLUP_ENABLE 0xB9
#define IT8786_LD7_REG_GPIO3_INTERNAL_PULLUP_ENABLE 0xBA
#define IT8786_LD7_REG_GPIO4_INTERNAL_PULLUP_ENABLE 0xBB
#define IT8786_LD7_REG_GPIO5_INTERNAL_PULLUP_ENABLE 0xBC
#define IT8786_LD7_REG_GPIO6_INTERNAL_PULLUP_ENABLE 0xBD
// bit == 0 -> alternate function
// bit == 1 -> simple io function
#define IT8786_LD7_REG_GPIO1_SIMPLE_IO_ENABLE 0xC0
#define IT8786_LD7_REG_GPIO2_SIMPLE_IO_ENABLE 0xC1
#define IT8786_LD7_REG_GPIO3_SIMPLE_IO_ENABLE 0xC2
#define IT8786_LD7_REG_GPIO4_SIMPLE_IO_ENABLE 0xC3
#define IT8786_LD7_REG_GPIO5_SIMPLE_IO_ENABLE 0xC4
// bit == 0 -> input mode
// bit == 1 -> output mode
#define IT8786_LD7_REG_GPIO1_SIMPLE_IO_OUTPUT_ENABLE 0xC8
#define IT8786_LD7_REG_GPIO2_SIMPLE_IO_OUTPUT_ENABLE 0xC9
#define IT8786_LD7_REG_GPIO3_SIMPLE_IO_OUTPUT_ENABLE 0xCA
#define IT8786_LD7_REG_GPIO4_SIMPLE_IO_OUTPUT_ENABLE 0xCB
#define IT8786_LD7_REG_GPIO5_SIMPLE_IO_OUTPUT_ENABLE 0xCC
#define IT8786_LD7_REG_GPIO6_SIMPLE_IO_OUTPUT_ENABLE 0xCD
#define IT8786_LD7_REG_GPIO7_SIMPLE_IO_OUTPUT_ENABLE 0xCE
#define IT8786_LD7_REG_GPIO8_SIMPLE_IO_OUTPUT_ENABLE 0xCF

#ifdef _DEBUG
static void _debug_scan_registers() {
    uint8_t regval = 0;
    /*regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);
    regval = LIBSIOGPIO_INB(0x0A57);*/
    /*LIBSIOGPIO_OUTB(0x0A56, 0x00);
    LIBSIOGPIO_OUTB(0x0A56, 0x01);
    LIBSIOGPIO_OUTB(0x0A56, 0x02);
    LIBSIOGPIO_OUTB(0x0A56, 0x04);
    LIBSIOGPIO_OUTB(0x0A56, 0x08);
    LIBSIOGPIO_OUTB(0x0A56, 0x00);
    LIBSIOGPIO_OUTB(0x0A56, 0x0F);
    LIBSIOGPIO_OUTB(0x0A56, 0x00);*/

    regval = sio_read_register(IT8786_GLOBAL_REG_CONFIGURATION_CONTROL);
    regval = sio_read_register(IT8786_GLOBAL_REG_LOGICAL_DEVICE_NUMBER);
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
    regval = sio_read_register(IT8786_GLOBAL_REG_LOGICAL_DEVICE_NUMBER);
    regval = sio_read_register(IT8786_GLOBAL_REG_GPIO1_MULTIFUNCTION_PIN_SELECTION);
    regval = sio_read_register(IT8786_GLOBAL_REG_GPIO2_MULTIFUNCTION_PIN_SELECTION);
    regval = sio_read_register(IT8786_GLOBAL_REG_GPIO3_MULTIFUNCTION_PIN_SELECTION);
    regval = sio_read_register(IT8786_GLOBAL_REG_GPIO4_MULTIFUNCTION_PIN_SELECTION);
    regval = sio_read_register(IT8786_GLOBAL_REG_GPIO5_MULTIFUNCTION_PIN_SELECTION);
    regval = sio_read_register(IT8786_LD7_REG_GPIO1_POLARITY);
    regval = sio_read_register(IT8786_LD7_REG_GPIO2_POLARITY);
    regval = sio_read_register(IT8786_LD7_REG_GPIO3_POLARITY);
    regval = sio_read_register(IT8786_LD7_REG_GPIO4_POLARITY);
    regval = sio_read_register(IT8786_LD7_REG_GPIO5_POLARITY);
    regval = sio_read_register(IT8786_LD7_REG_GPIO1_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO2_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO3_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO4_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO5_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO6_INTERNAL_PULLUP_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO1_SIMPLE_IO_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO2_SIMPLE_IO_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO3_SIMPLE_IO_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO4_SIMPLE_IO_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO5_SIMPLE_IO_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO1_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO2_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO3_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO4_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO5_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO6_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO7_SIMPLE_IO_OUTPUT_ENABLE);
    regval = sio_read_register(IT8786_LD7_REG_GPIO8_SIMPLE_IO_OUTPUT_ENABLE);
    /*it8xxx_read_gpio_base_address();
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 0);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 1);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 2);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 3);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 4);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 5);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 6);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 7);
    it8xxx_config_gpio_pin(36, 0);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 0);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 1);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 2);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 3);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 4);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 5);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 6);
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 7);*/
}
#endif

void it8xxx_enter_mb_pnp_mode(uint16_t arg_index_ioport) {
    if (_global_sio_mb_pnp_mode_entered) {
        return;
    }
    if (arg_index_ioport == SIO_INDEX_IOPORT_0x2E) {
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x87);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x01);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x55);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x55);
    }
    else if (arg_index_ioport == SIO_INDEX_IOPORT_0x4E) {
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0x87);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0x01);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0x55);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0xAA);
    }
}

void it8xxx_exit_mb_pnp_mode() {
    if (!_global_sio_mb_pnp_mode_entered) {
        return;
    }
    sio_write_register(IT8786_GLOBAL_REG_CONFIGURATION_CONTROL, 0x02); // 0000_0010
}

uint16_t it8xxx_read_chip_id() {
    if (_global_sio_chip_id != SIO_INVALID_CHIP_ID) {
        return _global_sio_chip_id;
    }
    uint16_t retval_chip_id = 0;
    uint8_t chip_id_msb = 0;
    uint8_t chip_id_lsb = 0;
    chip_id_msb = sio_read_register(IT8786_GLOBAL_REG_CHIP_ID_MSB);
    if (chip_id_msb == 0xFF) {
        LIBSIOGPIO_DBG_LOG("invalid chip id");
        return SIO_INVALID_CHIP_ID;
    }
    chip_id_lsb = sio_read_register(IT8786_GLOBAL_REG_CHIP_ID_LSB);
    retval_chip_id = (chip_id_msb << 8) | chip_id_lsb;
#ifdef _DEBUG
    char log_line[128] = {0};
    snprintf(log_line, sizeof(log_line), "read IT8xxx chip id: 0x%x, however this will be replaced with 0x8786 inside libsiogpio for maximum serviceability", retval_chip_id);
    LIBSIOGPIO_DBG_LOG(log_line);
#endif
#ifdef _DEBUG
    _debug_scan_registers();
#endif
    // ignore the real chip and replace it with SIO_CHIP_ID_IT8786
    // this step is audacious under the assumption that all IT8xxx series SIO's register definitions (at least in the gpio and wdt aspects) conform IT8786's
    // this audacious move is out of the very concern (and ambition) to extend libsiogpio's serviceability to interface with all IT8xxx series than just a few specific parts
    retval_chip_id = SIO_CHIP_ID_IT8786;
    return retval_chip_id;
}

void it8xxx_select_logical_device(uint8_t arg_logical_device_num) {
    uint8_t selected_logical_device_num = 0;
    selected_logical_device_num = it8xxx_read_selected_logical_device();
    if (selected_logical_device_num != arg_logical_device_num) {
        sio_write_register(IT8786_GLOBAL_REG_LOGICAL_DEVICE_NUMBER, arg_logical_device_num);
    }
}

uint8_t it8xxx_read_selected_logical_device() {
    uint8_t retval_ldn = 0;
    retval_ldn = sio_read_register(IT8786_GLOBAL_REG_LOGICAL_DEVICE_NUMBER);
    return retval_ldn;
}

uint16_t it8xxx_read_gpio_base_address() {
    uint8_t gpio_base_addr_msb = 0;
    uint8_t gpio_base_addr_lsb = 0;
    uint16_t gpio_base_addr = 0;
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
    gpio_base_addr_msb = sio_read_register(IT8786_LD7_REG_SIMPLEIO_BASE_ADDRESS_MSB);
    gpio_base_addr_lsb = sio_read_register(IT8786_LD7_REG_SIMPLEIO_BASE_ADDRESS_LSB);
    gpio_base_addr = (gpio_base_addr_msb << 8) | gpio_base_addr_lsb;
    if (gpio_base_addr != 0x0000 && gpio_base_addr != 0xFFFF) {
#ifndef _WIN32 //linux
        int retval_int = ioperm(gpio_base_addr, 8, 1);
        if (retval_int == -1) {
            return SIO_INVALID_GPIO_BASE_ADDRESS;
        }
#endif
        return gpio_base_addr;
    }
    else {
        return SIO_INVALID_GPIO_BASE_ADDRESS;
    }
}

void it8xxx_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out) {
    // to config gpio pin:
    //   1. select multi-function (global reg)
    //   2. enable simple io (ldn 7 reg)
    //   3. set input / output (ldn 7 reg)
    uint8_t regval = 0;
    uint8_t bitmask = 0;
    uint8_t gpio_port_num = gpio_pin_num / 10;
    uint8_t gpio_pin_order = gpio_pin_num % 10;
    uint8_t regnum_gpio_multifunction_selection = 0;
    uint8_t regnum_gpio_simple_io_enable = 0;
    uint8_t regnum_gpio_output_enable = 0;
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
    if (gpio_port_num == 1) {
        regnum_gpio_multifunction_selection = IT8786_GLOBAL_REG_GPIO1_MULTIFUNCTION_PIN_SELECTION;
        regnum_gpio_simple_io_enable = IT8786_LD7_REG_GPIO1_SIMPLE_IO_ENABLE;
        regnum_gpio_output_enable = IT8786_LD7_REG_GPIO1_SIMPLE_IO_OUTPUT_ENABLE;
    }
    else if (gpio_port_num == 2) {
        regnum_gpio_multifunction_selection = IT8786_GLOBAL_REG_GPIO2_MULTIFUNCTION_PIN_SELECTION;
        regnum_gpio_simple_io_enable = IT8786_LD7_REG_GPIO2_SIMPLE_IO_ENABLE;
        regnum_gpio_output_enable = IT8786_LD7_REG_GPIO2_SIMPLE_IO_OUTPUT_ENABLE;
    }
    else if (gpio_port_num == 3) {
        regnum_gpio_multifunction_selection = IT8786_GLOBAL_REG_GPIO3_MULTIFUNCTION_PIN_SELECTION;
        regnum_gpio_simple_io_enable = IT8786_LD7_REG_GPIO3_SIMPLE_IO_ENABLE;
        regnum_gpio_output_enable = IT8786_LD7_REG_GPIO3_SIMPLE_IO_OUTPUT_ENABLE;
    }
    else if (gpio_port_num == 4) {
        regnum_gpio_multifunction_selection = IT8786_GLOBAL_REG_GPIO4_MULTIFUNCTION_PIN_SELECTION;
        regnum_gpio_simple_io_enable = IT8786_LD7_REG_GPIO4_SIMPLE_IO_ENABLE;
        regnum_gpio_output_enable = IT8786_LD7_REG_GPIO4_SIMPLE_IO_OUTPUT_ENABLE;
    }
    else if (gpio_port_num == 5) {
        regnum_gpio_multifunction_selection = IT8786_GLOBAL_REG_GPIO5_MULTIFUNCTION_PIN_SELECTION;
        regnum_gpio_simple_io_enable = IT8786_LD7_REG_GPIO5_SIMPLE_IO_ENABLE;
        regnum_gpio_output_enable = IT8786_LD7_REG_GPIO5_SIMPLE_IO_OUTPUT_ENABLE;
    }
    regval = sio_read_register(regnum_gpio_multifunction_selection);
    bitmask = 1 << gpio_pin_order;
    // GP56 and GP57 share the same bit
    if (gpio_pin_num == 56) {
        bitmask = 1 << 7;
    }
    if (!(regval & bitmask)) {
        sio_write_register(regnum_gpio_multifunction_selection, regval | bitmask);
    }
    // enable simple io
    regval = sio_read_register(regnum_gpio_simple_io_enable);
    if (!(regval & bitmask)) {
        sio_write_register(regnum_gpio_simple_io_enable, regval | bitmask);
    }
    // set input / output
    regval = sio_read_register(regnum_gpio_output_enable);
    if (regval & bitmask) {
        if (in_or_out) {
            sio_write_register(regnum_gpio_output_enable, regval & ~bitmask);
        }
    }
    else {
        if (!in_or_out) {
            sio_write_register(regnum_gpio_output_enable, regval | bitmask);
        }
    }
}

// for IT8xxx, the range of gpio_pin_num being 10-87
uint8_t it8xxx_get_gpio_pin_level(uint8_t gpio_pin_num) {
    uint8_t gpio_port_num = gpio_pin_num / 10;
    uint8_t gpio_pin_order = gpio_pin_num % 10;
    uint8_t regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + (gpio_port_num - 1));
    if (regval & (0x01 << gpio_pin_order)) {
        return 1;
    }
    else {
        return 0;
    }
}

void it8xxx_set_gpio_pin_level(uint8_t gpio_pin_num, uint8_t high_or_low) {
    uint8_t gpio_port_num = gpio_pin_num / 10;
    uint8_t gpio_pin_order = gpio_pin_num % 10;
    uint8_t bitmask = 0x01 << gpio_pin_order;
    uint8_t regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + (gpio_port_num - 1));
    uint8_t pin_current_level = regval & bitmask;
    if (pin_current_level > 0) {
        pin_current_level = 1;
    }
    else {
        pin_current_level = 0;
    }
    if (pin_current_level != high_or_low) {
        if (high_or_low == 1) {
            LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + (gpio_port_num - 1), regval | bitmask);
        }
        else if (high_or_low == 0) {
            LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + (gpio_port_num - 1), regval & ~bitmask);
        }
    }
}

void it8xxx_watchdog_set_timeout(uint8_t arg_timeout) {
    if (arg_timeout <= 0) {
        return;
    }
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
#ifdef _DEBUG
    uint8_t regval = 0;
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONTROL);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB);
#endif
    //sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB, arg_timeout >> 8);
    //sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB, arg_timeout & 0xFF);
    sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB, 0);
    sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB, arg_timeout);
#ifdef _DEBUG
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB);
#endif
}

void it8xxx_watchdog_start_timer() {
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
#ifdef _DEBUG
    uint8_t regval = 0;
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONTROL);
#endif
    sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION, 0xD0); // 1101_0000
#ifdef _DEBUG
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_MSB);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_TIMEOUT_VALUE_LSB);
#endif
}

void it8xxx_watchdog_stop_timer() {
    it8xxx_select_logical_device(IT8786_LDN_7_GPIO);
#ifdef _DEBUG
    uint8_t regval = 0;
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONTROL);
#endif
    sio_write_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION, 0x00);
#ifdef _DEBUG
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONFIGURATION);
    regval = sio_read_register(IT8786_LD7_REG_WATCH_DOG_TIMER_CONTROL);
#endif
}

void it8xxx_watchdog_refresh_timer() {
    it8xxx_watchdog_stop_timer();
    it8xxx_watchdog_set_timeout(_global_sio_watchdog_timeout);
    it8xxx_watchdog_start_timer();
}
