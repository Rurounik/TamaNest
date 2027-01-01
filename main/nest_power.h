// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// R107: program the sleep mux once, after the board drivers have selected
// their normal pin functions. Do not drive a shared bus or the SD data pins.
// The driver already gates SDMMC clock between commands. Bias the card's
// input when the S3 isolates its pads. The card can stay mounted.
static bool nest_sleep_pins(void)
{
    static const gpio_num_t low[] = {
        BSP_SD_CLK, BSP_I2S_MCLK, BSP_I2S_SCLK, BSP_I2S_LCLK, BSP_I2S_DOUT,
        BSP_POWER_AMP_IO,
#if !CONFIG_TAMANEST_BOARD_LCD154
        BSP_LCD_PCLK,
#endif
    };
    static const gpio_num_t high[] = {
        BSP_SD_CMD, BSP_SD_D0,
#if CONFIG_TAMANEST_BOARD_LCD154
        BSP_SD_D1, BSP_SD_D2, BSP_SD_D3,
#endif
    };
    // Keep RESET asserted when touch is unused, keep it released for a live
    // client. The LCD BSP already keeps its SPI and latch pins configured.
    bool ok = gpio_sleep_sel_dis(BSP_LCD_TOUCH_RST) == ESP_OK;
#if !CONFIG_TAMANEST_BOARD_LCD154
    ok &= gpio_sleep_sel_dis(BSP_LCD_CS) == ESP_OK;
    ok &= gpio_sleep_sel_dis(BSP_LCD_RST) == ESP_OK;
#endif
    for (unsigned group = 0; group < 2; ++group) {
        const gpio_num_t *pins = group ? high : low;
        unsigned count = group ? sizeof high / sizeof *high : sizeof low / sizeof *low;
        for (unsigned i = 0; i < count; ++i) {
            ok &= gpio_sleep_set_direction(pins[i], GPIO_MODE_DISABLE) == ESP_OK;
            ok &= gpio_sleep_set_pull_mode(pins[i], group ? GPIO_PULLUP_ONLY : GPIO_PULLDOWN_ONLY) == ESP_OK;
            ok &= gpio_sleep_sel_en(pins[i]) == ESP_OK;
        }
    }
    return ok;
}

static bool nest_chip_read(i2c_master_dev_handle_t d, uint8_t reg, uint8_t *v)
{
    return i2c_master_transmit_receive(d, &reg, 1, v, 1, 25) == ESP_OK;
}

static bool nest_chip_write(i2c_master_dev_handle_t d, uint8_t reg, uint8_t v)
{
    uint8_t pair[2] = {reg, v};
    return i2c_master_transmit(d, pair, 2, 25) == ESP_OK;
}

// ES7210 address alone isn't an identity. Both Waveshare schematics have
// this ADC, but it may be unpopulated. The ES8311 DAC is separate.
static bool nest_chip_idle(i2c_master_bus_handle_t bus, uint8_t addr)
{
    if (!bus || i2c_master_probe(bus, addr, 25) != ESP_OK) return false;
    i2c_device_config_t cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr, .scl_speed_hz = 100000 };
    i2c_master_dev_handle_t d;
    if (i2c_master_bus_add_device(bus, &cfg, &d) != ESP_OK) return false;
    uint8_t a, b;
    bool ok = false;
    if (addr == 0x40) {
        if (nest_chip_read(d, 0x3d, &a) && a == 0x72 &&
            nest_chip_read(d, 0x3e, &b) && b == 0x10) {
            // esp_codec_dev es7210_stop: microphones, bias, clocks, ADC.
            ok = true;
            for (uint8_t reg = 0x47; reg <= 0x4c; ++reg)
                ok &= nest_chip_write(d, reg, 0xff);
            ok &= nest_chip_write(d, 0x40, 0xc0);
            ok &= nest_chip_write(d, 0x01, 0x7f);
            ok &= nest_chip_write(d, 0x06, 0x07);
        }
    } else if (nest_chip_read(d, 0, &a) && a == 5 && nest_chip_read(d, 2, &b)) {
        // QMI8658 WHO_AM_I. motion_on() takes it out of standby on demand.
        ok = nest_chip_write(d, 8, 0) && nest_chip_write(d, 2, b | 1);
    }
    i2c_master_bus_rm_device(d);
    return ok;
}
static bool nest_mic_idle, nest_imu_idle, nest_pins_ok;
static void nest_idle_chips(void)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    nest_mic_idle = nest_chip_idle(bus, 0x40);
    nest_imu_idle = nest_chip_idle(bus, 0x6b) || nest_chip_idle(bus, 0x6a);
}
