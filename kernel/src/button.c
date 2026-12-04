#include <arm.h>
#include <encoder.h>
#include <exti.h>
#include <gpio.h>
#include <nvic.h>
#include <printk.h>
#include <stdint.h>
#include <unistd.h>
#include <button.h>
#include <systick.h>

#define NUM_BUTTONS 2

#define BUTTON1_PORT GPIO_B
#define BUTTON1_CHANNEL 5
#define BUTTON2_PORT GPIO_B
#define BUTTON2_CHANNEL 10

#define BUTTON1_IRQ 23
#define BUTTON2_IRQ 40

#define LEDR_PORT GPIO_B
#define LEDR_CHANNEL 6

#define LEDG_PORT GPIO_A
#define LEDG_CHANNEL 5

static button_func_t button_functions[NUM_BUTTONS] = {
    {.button_callback = NULL},
    {.button_callback = NULL}
};

// for debouncing
volatile uint32_t last_time_button1 = 0;
volatile uint32_t last_time_button2 = 0;

/** @brief call this after calling encoder_init */
void buttons_init() {
    gpio_init(BUTTON1_PORT, BUTTON1_CHANNEL, MODE_INPUT,
        OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_PULL_UP, ALT0);
    gpio_init(BUTTON2_PORT, BUTTON2_CHANNEL, MODE_INPUT,
        OUTPUT_PUSH_PULL, OUTPUT_SPEED_LOW, PUPD_PULL_UP, ALT0);

    enable_exti(BUTTON1_PORT, BUTTON1_CHANNEL, RISING_EDGE);
    enable_exti(BUTTON2_PORT, BUTTON2_CHANNEL, RISING_EDGE);

    //button1 has same irq as an encoder pin :(, assuming this is already enabled
    nvic_irq(BUTTON2_IRQ, IRQ_ENABLE);
}

void button_stop(button_t button) {
    if (button == BUTTON1) {
        disable_exti(BUTTON1_CHANNEL);
    } else {
        disable_exti(BUTTON2_CHANNEL);
    }
}


void sys_register_button_callback(button_t button, void (*callback)(void)){
    // if (button >= NUM_BUTTONS) {
    //     //return -1;
    // }
    button_functions[button].button_callback = callback;
};

void button1_irq_handler() {
    // debug button1
    // gpio_set(LEDR_PORT, LEDR_CHANNEL);
    // for (int i = 0; i < 100000; i++);
    // gpio_clr(LEDR_PORT, LEDR_CHANNEL);
    uint32_t curr_time = systick_get_ticks();
    uint32_t passed_ticks = curr_time - last_time_button1;
    exti_clear_pending_bit(BUTTON1_CHANNEL);
    if (passed_ticks > 5) {
        if (button_functions[BUTTON1].button_callback != NULL) {
            button_functions[BUTTON1].button_callback();
        }
        last_time_button1 = curr_time;
    }
}

void button2_irq_handler() {
    // debug button2
    // gpio_set(LEDG_PORT, LEDG_CHANNEL);
    // for (int i = 0; i < 100000; i++);
    // gpio_clr(LEDG_PORT, LEDG_CHANNEL);
    uint32_t curr_time = systick_get_ticks();
    uint32_t passed_ticks = curr_time - last_time_button2;
    exti_clear_pending_bit(BUTTON2_CHANNEL);
    if (passed_ticks > 5) {
        if (button_functions[BUTTON2].button_callback != NULL) {
            button_functions[BUTTON2].button_callback();
        }
        last_time_button2 = curr_time;
    }
}


