#include <stdlib.h>
#include <string.h>

#include <gpio.h>

#include "systick.h"
#include "lcd_driver.h"


#include "timer.h"
#include "nvic.h"

#include "arm.h"
#include "kernel.h"
#include "timer.h"
#include "i2c.h"
#include "lcd_driver.h"
#include "printk.h"
#include "uart_polling.h"
#include "uart.h"
#include "stdint.h"
#include "syscall.h"
#include "stdio.h"
#include "unistd.h"
#include "string.h"
#include "arm.h"
#include "pwm.h"
#include "motor_driver.h"
#include "encoder.h"
#include "button.h"

#define NUM_MOTORS 2

#define LEFT_TIMER 3
#define LEFT_CHANNEL 1
#define LEFT_GPIO_ALT 2

#define RIGHT_TIMER 2
#define RIGHT_CHANNEL 2
#define RIGHT_GPIO_ALT 1

#define LEDR_PORT GPIO_B
#define LEDR_CHANNEL 6

#define LEDG_PORT GPIO_A
#define LEDG_CHANNEL 5


#define BAUD_RATE_115200 115200

int kernel_main() {
  //Do not remove this function
    init_349();

    struct motor_timer left_timer = {
      .timer = LEFT_TIMER,
      .channel = LEFT_CHANNEL,
      .gpio_alt = LEFT_GPIO_ALT,
      .is_comp = false
    };

    struct motor_timer right_timer = {
      .timer = RIGHT_TIMER,
      .channel = RIGHT_CHANNEL,
      .gpio_alt = RIGHT_GPIO_ALT,
      .is_comp = false
    };

    struct pin left_pin1 = {
      .port = GPIO_A,
      .num = 7,
      .irq_num = 0 //??
    };

    struct pin left_pin2 = {
      .port = GPIO_A,
      .num = 8,
      .irq_num = 0 //??
    };

    struct pin left_en = {
      .port = GPIO_B,
      .num = 4,
      .irq_num = 0 //??
    };

    struct pin right_pin1 = {
      .port = GPIO_B,
      .num = 0,
      .irq_num = 0 //??
    };

    struct pin right_pin2 = {
      .port = GPIO_A,
      .num = 6,
      .irq_num = 0 //??
    };

    struct pin right_en = {
      .port = GPIO_B,
      .num = 3,
      .irq_num = 0 //??
    };



    struct motor_attr left_motor = {
      .motor_in1 = left_pin1,
      .motor_in2 = left_pin2,
      .motor_en = left_en,
      .timer = left_timer
    };

    struct motor_attr right_motor = {
      .motor_in1 = right_pin1,
      .motor_in2 = right_pin2,
      .motor_en = right_en,
      .timer = right_timer
    };


    struct pin left_enc_a = {
      .port = GPIO_A,
      .num = 4,
      .irq_num = 10
    };

    struct pin left_enc_b = {
      .port = GPIO_C,
      .num = 7,
      .irq_num = 23
    };

    struct pin right_enc_a = {
      .port = GPIO_A,
      .num = 1,
      .irq_num = 7
    };

    struct pin right_enc_b = {
      .port = GPIO_C,
      .num = 0,
      .irq_num = 6
    };

    struct encoder_pin_attr left_encoder = {
      .encoder_pin_a = left_enc_a,
      .encoder_pin_b = left_enc_b
    };

    struct encoder_pin_attr right_encoder = {
      .encoder_pin_a = right_enc_a,
      .encoder_pin_b = right_enc_b
    };

    motor_init(LEFT_MOTOR, &left_motor, &left_encoder);
    motor_init(RIGHT_MOTOR, &right_motor, &right_encoder);

    buttons_init();

    gpio_set(LEDR_PORT, LEDR_CHANNEL);
    for (int i = 0; i < 100000; i++);
    gpio_clr(LEDR_PORT, LEDR_CHANNEL);

    gpio_set(LEDG_PORT, LEDG_CHANNEL);
    for (int i = 0; i < 100000; i++);
    gpio_clr(LEDG_PORT, LEDG_CHANNEL);

    uart_init(BAUD_RATE_115200);

    // i2c_master_init();

    //sys_motor_set(LEFT_MOTOR, 50, FORWARD);
    //sys_motor_set(RIGHT_MOTOR, 50, FORWARD);

    enter_user_mode();  

    while(1){
    }
    

    return 0;
}
