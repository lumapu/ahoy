//-----------------------------------------------------------------------------
// Ahoy, https://ahoydtu.de
// Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
//-----------------------------------------------------------------------------

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <vector>

#define GPIO_NUM_NC (-1)
#define SIG_GPIO_OUT_IDX 256
#define GPIO_MATRIX_CONST_ZERO_INPUT 0x38

typedef int gpio_num_t;

typedef enum {
    GPIO_MODE_INPUT  = 1,
    GPIO_MODE_OUTPUT = 2,
} gpio_mode_t;

typedef struct {
        uint8_t spid_out;
        uint8_t spiq_in;
        uint8_t spiclk_out;
} spi_signal_conn_t;

static const spi_signal_conn_t spi_periph_signal[3] = {{1, 2, 3}, {11, 12, 13}, {21, 22, 23}};

struct GpioCall {
        enum Type { RESET, DIR, LEVEL, CONNECT_OUT, CONNECT_IN } type;
        gpio_num_t pin;
        uint32_t arg1;
        uint32_t arg2;
};

struct MockGpioState {
        int levels[64]        = {0};
        gpio_mode_t modes[64] = {GPIO_MODE_INPUT};
        std::vector<GpioCall> history;

        void reset() {
            for (int i = 0; i < 64; ++i) {
                levels[i] = 0;
                modes[i]  = GPIO_MODE_INPUT;
            }
            history.clear();
        }
};

inline MockGpioState& getMockGpio() {
    static MockGpioState state;
    return state;
}

inline void gpio_reset_pin(gpio_num_t pin) { getMockGpio().history.push_back({GpioCall::RESET, pin, 0, 0}); }

inline void gpio_set_direction(gpio_num_t pin, gpio_mode_t mode) {
    if (pin >= 0 && pin < 64)
        getMockGpio().modes[pin] = mode;
    getMockGpio().history.push_back({GpioCall::DIR, pin, static_cast<uint32_t>(mode), 0});
}

inline void gpio_set_level(gpio_num_t pin, uint32_t level) {
    if (pin >= 0 && pin < 64)
        getMockGpio().levels[pin] = level;
    getMockGpio().history.push_back({GpioCall::LEVEL, pin, level, 0});
}

inline void esp_rom_gpio_connect_out_signal(uint32_t gpio_num, uint32_t signal_idx, bool out_inv, bool oen_inv) {
    getMockGpio().history.push_back({GpioCall::CONNECT_OUT, static_cast<gpio_num_t>(gpio_num), signal_idx, 0});
}

inline void esp_rom_gpio_connect_in_signal(uint32_t gpio_num, uint32_t signal_idx, bool inv) {
    getMockGpio().history.push_back({GpioCall::CONNECT_IN, static_cast<gpio_num_t>(gpio_num), signal_idx, 0});
}

inline int gpio_get_level(gpio_num_t pin) {
    if (pin >= 0 && pin < 64) {
        return getMockGpio().levels[pin];
    }
    return 1;
}