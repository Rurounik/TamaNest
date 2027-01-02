/* Battery level: X-Powers AXP2101 power chip on the shared I2C bus (address 0x34). Its built-in fuel
 * gauge gives the charge in percent (register 0xA4). Register numbers from XPowersLib (Waveshare example). */
#include "battery_axp2101.h"
#include "sdkconfig.h"
#if !CONFIG_TAMANEST_BOARD_LCD154
#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"

#define AXP_ADDR        0x34
#define REG_STATUS1     0x00   /* bit 3: battery present */
#define REG_STATUS2     0x01   /* bits 7..5: 1 = charging, 2 = discharging, 0 = standby */
#define REG_GAUGE_CTRL  0x18   /* bit 3: fuel gauge on */
#define REG_ADC_CTRL    0x30   /* bit 0: battery voltage measurement on */
#define REG_BAT_DET     0x68   /* bit 0: battery detection on */
#define REG_BAT_PERCENT 0xA4

static i2c_master_dev_handle_t s_dev;
static bool s_setup;

static bool rd(uint8_t reg, uint8_t *v)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, v, 1, 100) == ESP_OK;
}

static void set_bit(uint8_t reg, uint8_t bit)
{
    uint8_t v;
    if (!rd(reg, &v) || (v & (1u << bit))) return;
    uint8_t b[2] = { reg, (uint8_t)(v | (1u << bit)) };
    i2c_master_transmit(s_dev, b, 2, 100);
}

// The ESP, display and SD socket share DCDC1. Never disable this
// rail or alter its voltage. AXP2101 REG81 bit 2 = force PWM. Most
// boards are already automatic, so normally there is no write at all.
#define REG_DCDC_MODE   0x81
#define FORCE_PWM1      0x04
static bool s_restore_pwm;
static bool pwm_set(uint8_t v)
{
    uint8_t pair[2] = { REG_DCDC_MODE, v };
    return i2c_master_transmit(s_dev, pair, 2, 25) == ESP_OK;
}

void battery_nap_end(void)
{
    for (int n = 0; n < 2 && s_restore_pwm; ++n) {
        uint8_t mode;
        if (rd(REG_DCDC_MODE, &mode) &&
            ((mode & FORCE_PWM1) || pwm_set(mode | FORCE_PWM1))) s_restore_pwm = false;
    }
}

bool battery_nap_begin(void)
{
    uint8_t status, id, mode;
    if (!s_dev || !rd(REG_STATUS1, &status) || (status & 0x28) != 0x08) return false;
    if (s_restore_pwm) battery_nap_end();
    if (s_restore_pwm || !rd(0x03, &id) || id != 0x4a ||
        !rd(REG_DCDC_MODE, &mode) || !(mode & FORCE_PWM1)) return true;
    // Arm restoration even on a missing ACK. The write might have landed.
    s_restore_pwm = true;
    return pwm_set(mode & ~FORCE_PWM1);
}

// M!X test only. Bypass the UI's 10 s cache. Bound I2C latency on
// a key wake and discard samples if VBUS is present or the ADC rolls over.
// No writes to the gauge, no new alarms and no changes to the UI estimate.
int battery_nap_sample(int *pct)
{
    static const uint8_t reg[] = {REG_STATUS1, REG_BAT_PERCENT, 0x34, 0x35, 0x34};
    uint8_t v[sizeof reg];
    *pct = -1;
    if (!s_dev) return 0;
    for (unsigned i = 0; i < sizeof reg; ++i)
        if (i2c_master_transmit_receive(s_dev, &reg[i], 1, &v[i], 1, 5) != ESP_OK)
            return 0;
    if (v[0] & 0x20) { *pct = -2; return 0; }
    if (!(v[0] & 8) || v[1] > 100 || v[2] != v[4]) return 0;
    *pct = v[1];
    return ((v[2] & 0x3f) << 8) | v[3];
}

bool battery_read(int *pct, bool *charging)
{
    if (!s_dev) {
        i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
        if (!bus) return false;
        i2c_device_config_t cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = AXP_ADDR, .scl_speed_hz = 100000 };
        if (i2c_master_bus_add_device(bus, &cfg, &s_dev) != ESP_OK) { s_dev = NULL; return false; }
    }
    if (!s_setup) {                      /* make sure detection and the gauge are running (harmless if already on) */
        set_bit(REG_BAT_DET, 0);
        set_bit(REG_ADC_CTRL, 0);
        set_bit(REG_GAUGE_CTRL, 3);
        s_setup = true;
    }
    uint8_t s1, s2, p;
    if (!rd(REG_STATUS1, &s1) || !rd(REG_STATUS2, &s2) || !rd(REG_BAT_PERCENT, &p)) return false;
    *charging = (s2 >> 5) == 1;
    *pct = (s1 & 0x08) ? (p > 100 ? 100 : p) : -1;
    return true;
}

int battery_mv(void)
{
    uint8_t h, l, s1;
    if (!s_dev || !rd(REG_STATUS1, &s1) || !(s1 & 0x08)) return 0;
    if (!rd(0x34, &h) || !rd(0x35, &l)) return 0;   /* 14-bit battery voltage, 1 mV per step */
    return ((h & 0x3F) << 8) | l;
}

/* USB power present (AXP2101 status 1, bit 5 "VBUS good"), 2026-11-22: while plugged in the board must not
 * light-sleep, or its USB connection to the computer drops (and with it the log). */
bool battery_usb_power(void)
{
    if (!s_dev) { int p; bool c; battery_read(&p, &c); }
    uint8_t v;
    return s_dev && rd(REG_STATUS1, &v) && (v & 0x20);
}

/* Switch the whole board off, like holding the PWR key (AXP2101 register 0x10 "common configuration", bit 0:
 * software power off). The PWR key switches it on again. 2026-11-22. */
void battery_power_off(void)
{
    if (!s_dev) { int p; bool c; battery_read(&p, &c); }
    if (s_dev) set_bit(0x10, 0);
}
#endif
