#include "../include/libsiogpio_internal.h"
#include "../include/sio_common.h"
#include "../include/sio_it8xxx.h"
#include "../include/sio_nct6xxx.h"

uint16_t _global_sio_index_ioport = SIO_INDEX_IOPORT_0x2E;
uint16_t _global_sio_data_ioport = SIO_DATA_IOPORT_0x2F;
bool _global_sio_mb_pnp_mode_entered = false;
uint16_t _global_sio_chip_id = SIO_INVALID_CHIP_ID;
uint16_t _global_sio_gpio_base_address = SIO_INVALID_GPIO_BASE_ADDRESS;
uint8_t _global_sio_watchdog_timeout = 0;

uint8_t sio_read_register(uint8_t arg_regnum) {
    LIBSIOGPIO_OUTB(_global_sio_index_ioport, arg_regnum);
    return LIBSIOGPIO_INB(_global_sio_data_ioport);
}

void sio_write_register(uint8_t arg_regnum, uint8_t arg_regval) {
    LIBSIOGPIO_OUTB(_global_sio_index_ioport, arg_regnum);
    LIBSIOGPIO_OUTB(_global_sio_data_ioport, arg_regval);
}

static uint16_t _sio_try_enter_mb_pnp_mode_then_read_chip_id(uint16_t arg_index_ioport) {
    uint16_t tmp_chip_id = SIO_INVALID_CHIP_ID;
    LIBSIOGPIO_DBG_LOG("assuming it8xxx SIO, try to enter mb_pnp mode");
    it8xxx_enter_mb_pnp_mode(arg_index_ioport);
    LIBSIOGPIO_DBG_LOG("trying to read it8xxx chip id");
    tmp_chip_id = it8xxx_read_chip_id();
    if (tmp_chip_id != SIO_INVALID_CHIP_ID) {
        return tmp_chip_id;
    }
    LIBSIOGPIO_DBG_LOG("assuming nct6xxx SIO, try to enter mb_pnp mode");
    nct6xxx_enter_mb_pnp_mode(arg_index_ioport);
    tmp_chip_id = nct6xxx_read_chip_id();
    if (tmp_chip_id != SIO_INVALID_CHIP_ID) {
        return tmp_chip_id;
    }
    return SIO_INVALID_CHIP_ID;
}

bool sio_enter_mb_pnp_mode() {
    if (_global_sio_mb_pnp_mode_entered) {
        return true;
    }
    if (_global_sio_chip_id != SIO_INVALID_CHIP_ID) {
        if (_global_sio_chip_id == SIO_CHIP_ID_IT8728 ||
            _global_sio_chip_id == SIO_CHIP_ID_IT8786) {
            it8xxx_enter_mb_pnp_mode(_global_sio_index_ioport);
        }
        else if (_global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
            _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
            _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
            nct6xxx_enter_mb_pnp_mode(_global_sio_index_ioport);
        }
        _global_sio_mb_pnp_mode_entered = true;
        return true;
    }
    uint16_t tmp_chip_id = SIO_INVALID_CHIP_ID;
    _global_sio_index_ioport = SIO_INDEX_IOPORT_0x2E;
    _global_sio_data_ioport = SIO_DATA_IOPORT_0x2F;
    tmp_chip_id = _sio_try_enter_mb_pnp_mode_then_read_chip_id(SIO_INDEX_IOPORT_0x2E);
    if (tmp_chip_id != SIO_INVALID_CHIP_ID) {
        _global_sio_mb_pnp_mode_entered = true;
        _global_sio_chip_id = tmp_chip_id;
        return true;
    }
    _global_sio_index_ioport = SIO_INDEX_IOPORT_0x4E;
    _global_sio_data_ioport = SIO_DATA_IOPORT_0x4F;
    tmp_chip_id = _sio_try_enter_mb_pnp_mode_then_read_chip_id(SIO_INDEX_IOPORT_0x4E);
    if (tmp_chip_id != SIO_INVALID_CHIP_ID) {
        _global_sio_mb_pnp_mode_entered = true;
        _global_sio_chip_id = tmp_chip_id;
        return true;
    }
    return false;
}

void sio_exit_mb_pnp_mode() {
    if (!_global_sio_mb_pnp_mode_entered) {
        return;
    }
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_exit_mb_pnp_mode();
        _global_sio_mb_pnp_mode_entered = false;
    }
    else if (
        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_exit_mb_pnp_mode();
        _global_sio_mb_pnp_mode_entered = false;
    }
}

uint16_t sio_read_chip_id() {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        return it8xxx_read_chip_id();
    }
    else if (
        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        return nct6xxx_read_chip_id();
    }
    return SIO_INVALID_CHIP_ID;
}

void sio_select_logical_device(uint8_t arg_logical_device_num) {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_select_logical_device(arg_logical_device_num);
#ifdef _DEBUG
        uint8_t tmp_selected_ldn = 0;
        tmp_selected_ldn = it8xxx_read_selected_logical_device();
#endif
    }
    else if (
        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_select_logical_device(arg_logical_device_num);
    }
}

uint16_t sio_read_gpio_base_address() {
    uint16_t gpio_base_addr = SIO_INVALID_GPIO_BASE_ADDRESS;
    if (_global_libsiogpio_operational_peculiarity == LIBSIOGPIO_OPERATIONAL_PECULIARITY_K32) {
        LIBSIOGPIO_DBG_LOG("due to K32's pecularity, the gpio base addr is fixed to 0x0a50 (instead of retrieving from SIO reg)");
        gpio_base_addr = 0x0A50;
    }
    else {
        if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
            _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
            gpio_base_addr = it8xxx_read_gpio_base_address();
        }
        else if (
            _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
            _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
            _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
            gpio_base_addr = nct6xxx_read_gpio_base_address();
        }
    }
    _global_sio_gpio_base_address = gpio_base_addr;
    return gpio_base_addr;
}

//void sio_config_gpio_pin(uint8_t gpio_pin_num, bool in_or_out) {
//    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
//        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
//        it8xxx_config_gpio_pin(gpio_pin_num, in_or_out);
//    }
//    else if (
//        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
//        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
//        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
//        nct6xxx_config_gpio_pin(gpio_pin_num, in_or_out);
//    }
//}

uint8_t sio_get_gpio_pin_level(uint8_t arg_gpio_pin_num) {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        return it8xxx_get_gpio_pin_level(arg_gpio_pin_num);
    }
    else if (
        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        return nct6xxx_get_gpio_pin_level(arg_gpio_pin_num);
    }
    return 0;
}

void sio_set_gpio_pin_level(uint8_t gpio_pin_num, uint8_t high_or_low) {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_set_gpio_pin_level(gpio_pin_num, high_or_low);
    }
    else if (
        _global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_set_gpio_pin_level(gpio_pin_num, high_or_low);
    }
}

void sio_watchdog_set_timeout(uint8_t arg_timeout) {
    _global_sio_watchdog_timeout = arg_timeout;
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_watchdog_set_timeout(arg_timeout);
    }
    else if (_global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_watchdog_set_timeout(arg_timeout);
    }
}

void sio_watchdog_start_timer() {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_watchdog_start_timer();
    }
    else if (_global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_watchdog_start_timer();
    }
}

void sio_watchdog_stop_timer() {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_watchdog_stop_timer();
    }
    else if (_global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_watchdog_stop_timer();
    }
}

void sio_watchdog_refresh_timer() {
    if (_global_sio_chip_id == SIO_CHIP_ID_IT8786 ||
        _global_sio_chip_id == SIO_CHIP_ID_IT8728) {
        it8xxx_watchdog_refresh_timer();
    }
    else if (_global_sio_chip_id == SIO_CHIP_ID_NCT6122 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6126 ||
        _global_sio_chip_id == SIO_CHIP_ID_NCT6797) {
        nct6xxx_watchdog_refresh_timer();
    }
}
