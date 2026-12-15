/*
 * inputs.c — Core 0 input handling.
 *
 * Debounced buttons, quadrature rotary encoders, push-button detection.
 * Polling-based (no IRQs) for deterministic behaviour.
 */

#include "inputs.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"

static const uint button_pins[NUM_BUTTONS] = BUTTON_PINS;

/* Button state: last raw reading, debounce timestamp, pressed flag */
static bool button_state[NUM_BUTTONS];
static absolute_time_t button_debounce_time[NUM_BUTTONS];
static bool button_just_pressed[NUM_BUTTONS];

/* Encoder state */
static uint enc1_last_clk = 1;
static uint enc2_last_clk = 1;
static int8_t enc1_delta = 0;
static int8_t enc2_delta = 0;
static bool enc1_push = false;
static bool enc2_push = false;

/* Debounce timestamp for encoder push buttons */
static absolute_time_t enc1_btn_debounce = 0;
static absolute_time_t enc2_btn_debounce = 0;

void inputs_init(void) {
    /* Initialise buttons as inputs with pull-ups */
    for (int i = 0; i < NUM_BUTTONS; i++) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        gpio_pull_up(button_pins[i]);
        button_state[i] = true;   /* released (pull-up) */
        button_debounce_time[i] = get_absolute_time();
        button_just_pressed[i] = false;
    }

    /* Initialise encoder pins */
    gpio_init(ENC1_CLK); gpio_set_dir(ENC1_CLK, GPIO_IN); gpio_pull_up(ENC1_CLK);
    gpio_init(ENC1_DT);  gpio_set_dir(ENC1_DT,  GPIO_IN); gpio_pull_up(ENC1_DT);
    gpio_init(ENC1_BTN); gpio_set_dir(ENC1_BTN, GPIO_IN); gpio_pull_up(ENC1_BTN);

    gpio_init(ENC2_CLK); gpio_set_dir(ENC2_CLK, GPIO_IN); gpio_pull_up(ENC2_CLK);
    gpio_init(ENC2_DT);  gpio_set_dir(ENC2_DT,  GPIO_IN); gpio_pull_up(ENC2_DT);
    gpio_init(ENC2_BTN); gpio_set_dir(ENC2_BTN, GPIO_IN); gpio_pull_up(ENC2_BTN);

    enc1_last_clk = gpio_get(ENC1_CLK);
    enc2_last_clk = gpio_get(ENC2_CLK);
    enc1_btn_debounce = get_absolute_time();
    enc2_btn_debounce = get_absolute_time();
}

bool inputs_poll(uint8_t *button_presses, int8_t *enc1_delta_out, bool *enc1_push_out,
                 int8_t *enc2_delta_out, bool *enc2_push_out) {
    bool any_event = false;
    *button_presses = 0;
    *enc1_delta_out = 0;
    *enc1_push_out = false;
    *enc2_delta_out = 0;
    *enc2_push_out = false;

    absolute_time_t now = get_absolute_time();

    /* --- Buttons --- */
    for (int i = 0; i < NUM_BUTTONS; i++) {
        bool pressed = (gpio_get(button_pins[i]) == 0);  /* active low */
        bool was_pressed = button_state[i];

        if (pressed != was_pressed) {
            if (absolute_time_diff_us(button_debounce_time[i], now) >= DEBOUNCE_MS * 1000) {
                button_state[i] = pressed;
                button_debounce_time[i] = now;
                if (pressed) {
                    button_just_pressed[i] = true;
                    *button_presses |= (1u << i);
                    any_event = true;
                }
            }
        } else {
            button_just_pressed[i] = false;
        }
    }

    /* --- Encoder 1 --- */
    uint enc1_clk = gpio_get(ENC1_CLK);
    uint enc1_dt  = gpio_get(ENC1_DT);

    if (enc1_clk != enc1_last_clk) {
        if (enc1_dt != enc1_clk) {
            enc1_delta = 1;   /* clockwise */
        } else {
            enc1_delta = -1;  /* counter-clockwise */
        }
        enc1_last_clk = enc1_clk;
        any_event = true;
    } else {
        enc1_delta = 0;
    }

    /* Encoder 1 push */
    bool enc1_btn_pressed = (gpio_get(ENC1_BTN) == 0);
    if (enc1_btn_pressed && absolute_time_diff_us(enc1_btn_debounce, now) >= DEBOUNCE_MS * 1000) {
        enc1_push = true;
        enc1_btn_debounce = now;
        any_event = true;
    } else {
        enc1_push = false;
    }

    /* --- Encoder 2 --- */
    uint enc2_clk = gpio_get(ENC2_CLK);
    uint enc2_dt  = gpio_get(ENC2_DT);

    if (enc2_clk != enc2_last_clk) {
        if (enc2_dt != enc2_clk) {
            enc2_delta = 1;
        } else {
            enc2_delta = -1;
        }
        enc2_last_clk = enc2_clk;
        any_event = true;
    } else {
        enc2_delta = 0;
    }

    /* Encoder 2 push */
    bool enc2_btn_pressed = (gpio_get(ENC2_BTN) == 0);
    if (enc2_btn_pressed && absolute_time_diff_us(enc2_btn_debounce, now) >= DEBOUNCE_MS * 1000) {
        enc2_push = true;
        enc2_btn_debounce = now;
        any_event = true;
    } else {
        enc2_push = false;
    }

    *enc1_delta_out = enc1_delta;
    *enc1_push_out = enc1_push;
    *enc2_delta_out = enc2_delta;
    *enc2_push_out = enc2_push;

    return any_event;
}
