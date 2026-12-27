#include "../include/libsiogpio_internal.h"
#include "../include/sio_nct6xxx.h"

#ifdef _DEBUG
#include <stdio.h>
#endif

#define NCT6126_LDN_7_GPIO 0x07
#define NCT6126_LDN_8_GPIO_WDT1 0x08
#define NCT6126_LDN_9_GPIO 0x09

#define NCT6126_GLOBAL_REG_CHIP_ID_HIGH_BYTE 0x20
#define NCT6126_GLOBAL_REG_CHIP_ID_LOW_BYTE 0x21
#define NCT6126_GLOBAL_REG_LOGICAL_DEVICE_SELECTION 0x07

// gpio port activation status
#define NCT6126_LD7_REG_0x30 0x30
// bit == 0 -> output
// bit == 1 -> input
#define NCT6126_LD7_REG_GPIO0_IO    0xE0
#define NCT6126_LD7_REG_GPIO0_DATA  0xE1
// bit == 0 -> not inverting
// bit == 1 -> inverting
#define NCT6126_LD7_REG_GPIO0_INVERSION 0xE2
#define NCT6126_LD7_REG_GPIO0_STATUS    0xE3
#define NCT6126_LD7_REG_GPIO1_IO        0xE4
#define NCT6126_LD7_REG_GPIO1_DATA      0xE5
#define NCT6126_LD7_REG_GPIO1_INVERSION 0xE6
#define NCT6126_LD7_REG_GPIO1_STATUS    0xE7
#define NCT6126_LD7_REG_GPIO2_IO        0xE8
#define NCT6126_LD7_REG_GPIO2_DATA      0xE9
#define NCT6126_LD7_REG_GPIO2_INVERSION 0xEA
#define NCT6126_LD7_REG_GPIO2_STATUS    0xEB
#define NCT6126_LD7_REG_GPIO3_IO        0xEC
#define NCT6126_LD7_REG_GPIO3_DATA      0xED
#define NCT6126_LD7_REG_GPIO3_INVERSION 0xEE
#define NCT6126_LD7_REG_GPIO3_STATUS    0xEF
#define NCT6126_LD7_REG_GPIO4_IO        0xF0
#define NCT6126_LD7_REG_GPIO4_DATA      0xF1
#define NCT6126_LD7_REG_GPIO4_INVERSION 0xF2
#define NCT6126_LD7_REG_GPIO4_STATUS    0xF3
#define NCT6126_LD7_REG_GPIO5_IO        0xF4
#define NCT6126_LD7_REG_GPIO5_DATA      0xF5
#define NCT6126_LD7_REG_GPIO5_INVERSION 0xF6
#define NCT6126_LD7_REG_GPIO5_STATUS    0xF7
#define NCT6126_LD7_REG_GPIO6_IO        0xF8
#define NCT6126_LD7_REG_GPIO6_DATA      0xF9
#define NCT6126_LD7_REG_GPIO6_INVERSION 0xFA
#define NCT6126_LD7_REG_GPIO6_STATUS    0xFB
#define NCT6126_LD7_REG_GPIO7_IO        0xFC
#define NCT6126_LD7_REG_GPIO7_DATA      0xFD
#define NCT6126_LD7_REG_GPIO7_INVERSION 0xFE
#define NCT6126_LD7_REG_GPIO7_STATUS    0xFF

// gpio base address mode and wdt1 activation status
#define NCT6126_LD8_REG_0x30 0x30
// gpio base address msb
#define NCT6126_LD8_REG_0x60 0x60
// gpio base address lsb
#define NCT6126_LD8_REG_0x61 0x61
// WDT1 and KBC P20 Control Mode Register
#define NCT6126_LD8_REG_0xF0 0xF0
// WDT1 Counter Register
#define NCT6126_LD8_REG_0xF1 0xF1
// WDT1 Control & Status Register
#define NCT6126_LD8_REG_0xF2 0xF2

#define NCT6126_LD8_REG_GPIO0_MULTIFUNCTION_SELECT 0xE0
#define NCT6126_LD8_REG_GPIO1_MULTIFUNCTION_SELECT 0xE1
#define NCT6126_LD8_REG_GPIO2_MULTIFUNCTION_SELECT 0xE2
#define NCT6126_LD8_REG_GPIO3_MULTIFUNCTION_SELECT 0xE3
#define NCT6126_LD8_REG_GPIO4_MULTIFUNCTION_SELECT 0xE4
#define NCT6126_LD8_REG_GPIO5_MULTIFUNCTION_SELECT 0xE5
#define NCT6126_LD8_REG_GPIO6_MULTIFUNCTION_SELECT 0xE6
#define NCT6126_LD8_REG_GPIO67_MULTIFUNCTION_SELECT 0xE7
#define NCT6126_LD8_REG_GPIO7_MULTIFUNCTION_SELECT 0xE8
#define NCT6126_LD8_REG_GPIO8_MULTIFUNCTION_SELECT 0xE9
#define NCT6126_LD8_REG_GPIO9_MULTIFUNCTION_SELECT 0xEA
#define NCT6126_LD8_REG_GPIOA_MULTIFUNCTION_SELECT 0xEB
#define NCT6126_LD8_REG_GPIOB_MULTIFUNCTION_SELECT 0xEC

#define NCT6126_LD9_REG_0x30 0x30
#define NCT6126_LD9_REG_GPIO8_IO        0xF0
#define NCT6126_LD9_REG_GPIO8_DATA      0xF1
#define NCT6126_LD9_REG_GPIO8_INVERSION 0xF2
#define NCT6126_LD9_REG_GPIO8_STATUS    0xF3
#define NCT6126_LD9_REG_GPIO9_IO        0xF4
#define NCT6126_LD9_REG_GPIO9_DATA      0xF5
#define NCT6126_LD9_REG_GPIO9_INVERSION 0xF6
#define NCT6126_LD9_REG_GPIO9_STATUS    0xF7
#define NCT6126_LD9_REG_GPIOA_IO        0xF8
#define NCT6126_LD9_REG_GPIOA_DATA      0xF9
#define NCT6126_LD9_REG_GPIOA_INVERSION 0xFA
#define NCT6126_LD9_REG_GPIOA_STATUS    0xFB
#define NCT6126_LD9_REG_GPIOB_IO        0xFC
#define NCT6126_LD9_REG_GPIOB_DATA      0xFD
#define NCT6126_LD9_REG_GPIOB_INVERSION 0xFE
#define NCT6126_LD9_REG_GPIOB_STATUS    0xFF

#ifdef _DEBUG
static void _debug_scan_registers() {
    uint8_t regval = 0;
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
    regval = sio_read_register(NCT6126_LD8_REG_0x30);
    regval = sio_read_register(NCT6126_LD8_REG_0xF0);
    regval = sio_read_register(NCT6126_LD8_REG_0xF1);
    regval = sio_read_register(NCT6126_LD8_REG_0xF2);
    nct6xxx_select_logical_device(NCT6126_LDN_7_GPIO);
    regval = sio_read_register(NCT6126_LD7_REG_0x30);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO0_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO0_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO0_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO0_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO1_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO1_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO1_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO1_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO2_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO2_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO2_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO2_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO3_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO3_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO3_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO3_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO4_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO4_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO4_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO4_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO5_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO5_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO5_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO5_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO6_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO6_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO6_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO6_STATUS);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO7_IO);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO7_DATA);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO7_INVERSION);
    regval = sio_read_register(NCT6126_LD7_REG_GPIO7_STATUS);
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO0_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO1_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO2_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO3_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO4_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO5_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO6_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO67_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO7_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO8_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIO9_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIOA_MULTIFUNCTION_SELECT);
    regval = sio_read_register(NCT6126_LD8_REG_GPIOB_MULTIFUNCTION_SELECT);
    nct6xxx_select_logical_device(NCT6126_LDN_9_GPIO);
    regval = sio_read_register(NCT6126_LD9_REG_0x30);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO8_IO);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO8_DATA);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO8_INVERSION);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO8_STATUS);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO9_IO);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO9_DATA);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO9_INVERSION);
    regval = sio_read_register(NCT6126_LD9_REG_GPIO9_STATUS);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOA_IO);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOA_DATA);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOA_INVERSION);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOA_STATUS);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOB_IO);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOB_DATA);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOB_INVERSION);
    regval = sio_read_register(NCT6126_LD9_REG_GPIOB_STATUS);
    uint16_t gpio_base_addr = nct6xxx_read_gpio_base_address();
    regval = LIBSIOGPIO_INB(gpio_base_addr + 0);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 0);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 1);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 2);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 3);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 4);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 5);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
    LIBSIOGPIO_OUTB(gpio_base_addr + 0, 6);
    regval = LIBSIOGPIO_INB(gpio_base_addr + 2);
}
#endif

void nct6xxx_enter_mb_pnp_mode(uint16_t arg_index_ioport) {
    if (_global_sio_mb_pnp_mode_entered) {
        return;
    }
    if (arg_index_ioport == SIO_INDEX_IOPORT_0x2E) {
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x87);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x2E, 0x87);
    }
    else if (arg_index_ioport == SIO_INDEX_IOPORT_0x4E) {
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0x87);
        LIBSIOGPIO_OUTB(SIO_INDEX_IOPORT_0x4E, 0x87);
    }
}

void nct6xxx_exit_mb_pnp_mode() {
    if (!_global_sio_mb_pnp_mode_entered) {
        return;
    }
    LIBSIOGPIO_OUTB(_global_sio_index_ioport, 0xAA);
}

uint16_t nct6xxx_read_chip_id() {
    if (_global_sio_chip_id != SIO_INVALID_CHIP_ID) {
        return _global_sio_chip_id;
    }
    uint16_t chip_id = 0;
    uint8_t chip_id_msb = 0;
    uint8_t chip_id_lsb = 0;
    chip_id_msb = sio_read_register(NCT6126_GLOBAL_REG_CHIP_ID_HIGH_BYTE);
    if (chip_id_msb == 0xFF || chip_id_msb == 0x00) {
        return SIO_INVALID_CHIP_ID;
    }
    chip_id_lsb = sio_read_register(NCT6126_GLOBAL_REG_CHIP_ID_LOW_BYTE);
    chip_id = (chip_id_msb << 8) | chip_id_lsb;
#ifdef _DEBUG
    char log_line[128] = { 0 };
    snprintf(log_line, sizeof(log_line), "read NCT6xxx chip id: 0x%x, however this will be replaced with 0xD283 (NCT6126) inside libsiogpio for maximum serviceability", chip_id);
    LIBSIOGPIO_DBG_LOG(log_line);
#endif
    chip_id = SIO_CHIP_ID_NCT6126;
    return chip_id;
}

void nct6xxx_select_logical_device(uint8_t arg_logical_device_num) {
    uint8_t selected_logical_device_num = nct6xxx_read_selected_logical_device();
    if (selected_logical_device_num != arg_logical_device_num) {
        sio_write_register(NCT6126_GLOBAL_REG_LOGICAL_DEVICE_SELECTION, arg_logical_device_num);
    }
#ifdef _DEBUG
    selected_logical_device_num = nct6xxx_read_selected_logical_device();
#endif
}

uint8_t nct6xxx_read_selected_logical_device() {
    uint8_t retval_ldn = 0;
    retval_ldn = sio_read_register(NCT6126_GLOBAL_REG_LOGICAL_DEVICE_SELECTION);
    return retval_ldn;
}

static void _nct6xxx_activate_gpio_base_address_mode() {
    uint8_t regval = 0;
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
    // bit0 -> WDT activation status
    // bit1 -> GPIO Base Address mode activation status
    regval = sio_read_register(NCT6126_LD8_REG_0x30);
    // set bit1
    if (regval & ~0x01) {
        sio_write_register(NCT6126_LD8_REG_0x30, regval | 0x01);
    }
}

uint16_t nct6xxx_read_gpio_base_address() {
    uint8_t gpio_base_addr_msb = 0;
    uint8_t gpio_base_addr_lsb = 0;
    uint16_t gpio_base_addr = 0;
    _nct6xxx_activate_gpio_base_address_mode();
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
    gpio_base_addr_msb = sio_read_register(NCT6126_LD8_REG_0x60);
    gpio_base_addr_lsb = sio_read_register(NCT6126_LD8_REG_0x61);
    gpio_base_addr = (gpio_base_addr_msb << 8) | gpio_base_addr_lsb;
    if (gpio_base_addr != 0x0000 && gpio_base_addr != 0xFFFF) {
#ifndef _WIN32 // linux
        int retval_int = ioperm(gpio_base_addr, 7, 1);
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

void nct6xxx_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out) {

}

// for NCT6xxx, the range of gpio_pin_num being 0-96
uint8_t nct6xxx_get_gpio_pin_level(uint8_t arg_gpio_pin_num) {
    // sio_gpio_base_address + 0 -> GSR (GPIO Select Register)
    // sio_gpio_base_address + 1 -> IOR (GPIO I/O Register)
    // sio_gpio_base_address + 2 -> DAT (GPIO Data Register)
    // sio_gpio_base_address + 3 -> INV (GPIO Inversion Register)
    // sio_gpio_base_address + 4 -> DST (GPIO Status Register)
    uint8_t gpio_port_num = arg_gpio_pin_num / 10;
    uint8_t gpio_pin_order = arg_gpio_pin_num % 10;
    uint8_t regval = 0;
    uint8_t bitmask = 1 << gpio_pin_order;
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 0);
    if (regval != gpio_port_num) {
        LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + 0, gpio_port_num);
    }
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 2);
    if (regval & bitmask) {
        return 1;
    }
    else {
        return 0;
    }
}

void nct6xxx_set_gpio_pin_level(uint8_t arg_gpio_pin_num, uint8_t arg_high_or_low) {
    uint8_t gpio_port_num = arg_gpio_pin_num / 10;
    uint8_t gpio_pin_order = arg_gpio_pin_num % 10;
    uint8_t pin_current_level = 0;
    uint8_t regval = 0;
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 0);
    if (regval != gpio_port_num) {
        LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + 0, gpio_port_num);
#ifdef _DEBUG
        regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 0);
#endif
    }
    regval = LIBSIOGPIO_INB(_global_sio_gpio_base_address + 2);
    pin_current_level = (regval & (1 << gpio_pin_order)) > 0 ? 1 : 0;
    if (pin_current_level != arg_high_or_low) {
        uint8_t bitmask = 1 << gpio_pin_order;
        if (arg_high_or_low == 1) {
            LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + 2, regval | bitmask);
        }
        else if (arg_high_or_low == 0) {
            LIBSIOGPIO_OUTB(_global_sio_gpio_base_address + 2, regval & ~bitmask);
        }
    }
}

void nct6xxx_watchdog_set_timeout(uint8_t arg_timeout) {
    uint8_t regval = 0;
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0x30);
#endif
    // set bit0 to activate WDT1
    if (!(regval & 0x01)) {
        sio_write_register(NCT6126_LD8_REG_0x30, regval | 0x01);
#ifdef _DEBUG
        regval = sio_read_register(NCT6126_LD8_REG_0x30);
#endif
    }
    // NCT6122_LD8_REG_0xF0
    // bit4-bit7: reserved
    // bit3: WDT1 count mode, 0 > second, 1 > minute
    // bit2: enable the rising edge of a KBC reset to issue a time-out event, 0 > disable, 1 > enable
    // bit1: enable WDT1 output low pulse to KBRST#, 0 > disable, 1 > enable
    // bit0: WDT1 pulse or level mode select, 0 > pulse, 1 > level
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF0);
#endif
    sio_write_register(NCT6126_LD8_REG_0xF0, 0x06); // 0000_0110, second, enable KBC, enable KBRST#, pulse
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF0);
#endif
    // NCT6122_LD8_REG_0xF2
    // bit7: mouse interrupt reset enables WDT1 timer reload, 0 > disable (WDT1 is not affected by mouse interrupt), 1 > enable
    // bit6: keyboard interrupt reset enables WDT1 timer reload, 0 > disable, 1 > enable
    // bit5: trigger WDT1 event immediately upon setting this bit (this bit is self-clearing)
    // bit4: WDT1 status, 0 > WDT1 is running, 1 > WDT1 issues time-out event
    // bit0-bit3: WDT1 IRQ
    regval = sio_read_register(NCT6126_LD8_REG_0xF2);
    regval = regval & (~0xc0); // clear bit6 and bit7
    sio_write_register(NCT6126_LD8_REG_0xF2, regval);
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF2);
#endif
}

void nct6xxx_watchdog_start_timer() {
    uint8_t regval = 0;
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
    // NCT6122_LD8_REG_0xF1
// WDT1 time-out value, writing non-zero to this register causes the counter to start counting down
// reading this register returns the current value in the counter (not the time-out value)
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF1);
#endif
    sio_write_register(NCT6126_LD8_REG_0xF1, _global_sio_watchdog_timeout);
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF1);
#endif
}

void nct6xxx_watchdog_stop_timer() {
    uint8_t regval = 0;
    nct6xxx_select_logical_device(NCT6126_LDN_8_GPIO_WDT1);
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0x30);
#endif
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF1);
#endif
    sio_write_register(NCT6126_LD8_REG_0xF1, 0);
#ifdef _DEBUG
    regval = sio_read_register(NCT6126_LD8_REG_0xF1);
#endif

}

void nct6xxx_watchdog_refresh_timer() {
    nct6xxx_watchdog_stop_timer();
    nct6xxx_watchdog_start_timer();
}
