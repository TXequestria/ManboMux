// Board pin reference: RTLPlayground's rtl837x_pins.c and PCB profiles.
#pragma codeseg BANK1
#pragma constseg BANK1

#include "asic.h"
#include "gpio.h"
#include "hardware.h"

#ifdef SIRIVISIONMUX
#include "rtl837x_regs.h"
#endif

// The fixed pin mux uses SCL3 on both boards, SDA3 on Xiaomi and SDA4
// on Sirivision. These are I2C channel numbers, distinct from GPIO numbers.
#if !defined(SFP_I2C_SCL_BUS) || \
    !defined(SFP_I2C_SDA_BUS)
#error "SFP I2C bus configuration is missing."
#endif

#if SFP_I2C_SCL_BUS != 3
#error "Current pinmux implementation requires SCL3."
#endif

#ifdef XIAOMIMUX

#if SFP_I2C_SDA_BUS != 3
#error "Xiaomi trunk requires SDA3."
#endif

#elif defined(SIRIVISIONMUX)

#if SFP_I2C_SDA_BUS != 4
#error "Sirivision trunk requires SDA4."
#endif

#endif

// Each pair of ASIC register offsets covers two 32-bit banks. GPIO32
// uses bit 0 of the high bank. The SDK reserves bit 31 in the high
// input, output and output-enable registers.
// The Sirivision reset button uses the high-bank pull controls below.
// GPIO_OUT0/1 are the output latches.
#define REG_OUTPUT_L 0x003Cu
#define REG_OUTPUT_H 0x0040u
// GPIO_IN0/1 report the raw input levels.
#define REG_INPUT_L 0x0044u
#define REG_INPUT_H 0x0048u
// GPIO_OE0/1 select output drive per pin.
#define REG_DIRECTION_L 0x004Cu
#define REG_DIRECTION_H 0x0050u
// FORCE_PU_PD_EN, FORCE_PU and FORCE_PD control the pull overrides.
#define REG_PULL_ENABLE_L 0x7F9C
#define REG_PULL_ENABLE_H 0x7FA0
#define REG_PULL_UP_L 0x7FA4u
#define REG_PULL_UP_H 0x7FA8u
#define REG_PULL_DOWN_L 0x7FAC
#define REG_PULL_DOWN_H 0x7FB0

uint8_t gpio_read(uint8_t pin) __banked
{
    // The original read guard spans two 32-bit words and accepts index
    // 63, a reserved bit. Board profiles must use 0..62 or GPIO_INVALID.
    if (pin >= 64)
    {
        return GPIO_INVALID;
    }
    uint16_t addr;
    uint32_t mask;
    if (pin < 32)
    {
        addr = REG_INPUT_L;
        mask = (1UL << pin);
    }
    else
    {
        addr = REG_INPUT_H;
        mask = (1UL << (pin - 32));  // Rebase GPIO32..62 to bits 0..30.
    }
    uint32_t data = read_asic(addr);
    return (uint8_t)((data & mask) > 0);  // Return exactly 0 or 1.
}

// Update only the output latch. Configure the pin mux and direction
// separately. Serialize access throughout the read-modify-write.
void gpio_write(uint8_t pin, bool value) __banked
{
    // The write guard excludes the reserved high-bank bit 31 (GPIO63).
    if (pin >= 63)
    {
        return;
    }
    uint16_t addr;
    uint32_t mask;
    uint32_t data;
    if (pin < 32)
    {
        addr = REG_OUTPUT_L;
        mask = (1UL << pin);
    }
    else
    {
        addr = REG_OUTPUT_H;
        mask = (1UL << (pin - 32));
    }
    data = read_asic(addr);
    if (value)
    {
        data |= mask;
    }
    else
    {
        data &= ~mask;
    }
    write_asic(addr, data);
}

void gpio_init(void) __banked
{

#if (defined(XIAOMIMUX) && !defined(SIRIVISIONMUX))

    // Xiaomi wires active-low module detection to GPIO37. Clearing
    // GPIO_OE1[5] makes that pin an input.
    uint32_t data = read_asic(REG_DIRECTION_H);
    uint32_t mask = (1UL << (SFP_DETECT_GPIO - 32));
    data &= ~mask;
    write_asic(REG_DIRECTION_H, data);
    return;

#elif (defined(SIRIVISIONMUX) && !defined(XIAOMIMUX))
#define PIN_MUX_GPIO30_ACL (1UL << 3)  // ACL_BIT3_EN.
#define PIN_MUX_GPIO54_ACL (1UL << 2)  // ACL_BIT2_EN.
    // Release GPIO30 and GPIO54 from the ACL output mux at 0x7F94.
    // Keep bits 1..0 intact. This register does not control ACL lookups.
    uint32_t data = read_asic(REG_PIN_MUX_2);
    data &= ~(PIN_MUX_GPIO30_ACL |
              PIN_MUX_GPIO54_ACL);
    write_asic(REG_PIN_MUX_2, data);
    data = read_asic(REG_DIRECTION_L);
    data &= ~(1UL << SFP_DETECT_GPIO);  // GPIO30 senses module presence.
    write_asic(REG_DIRECTION_L, data);
    data = read_asic(REG_DIRECTION_H);
    // GPIO37 senses signal loss (bit 5). GPIO54 reads the button (bit 22).
    data &= ~((1UL << (SFP_LOS_GPIO - 32)) | (1UL << (RESET_BUTTON_GPIO - 32)));
    write_asic(REG_DIRECTION_H, data);
    /* GPIO54: active-low reset button.
     * Enable internal pull-up following RTLPlayground.
     */
    uint32_t button_mask =
        1UL << (RESET_BUTTON_GPIO - 32u);

    // Force pull-up on, pull-down off, then enable the override.
    data = read_asic(REG_PULL_UP_H);
    data |= button_mask;
    write_asic(REG_PULL_UP_H, data);

    data = read_asic(REG_PULL_DOWN_H);
    data &= ~button_mask;
    write_asic(REG_PULL_DOWN_H, data);

    data = read_asic(REG_PULL_ENABLE_H);
    data |= button_mask;
    write_asic(REG_PULL_ENABLE_H, data);
#else
#error "unsupported hardware"
#endif
}
