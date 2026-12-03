/**
 * @file servok.c
 *
 * @brief Servo System Functions
 *
 * @date      
 *
 * @author Shriya 
 */

#include <unistd.h>
#include <syscall.h>
#include <gpio.h>

#define UNUSED __attribute__((unused))

#define NUM_SERVOS 2
#define BASE_TICKS 5

// channel 0 = D7 (PA_8), channel 1 = D6 (PB_10)
static const gpio_port servo_port[NUM_SERVOS] = {GPIO_A, GPIO_B};
static const uint8_t servo_pin[NUM_SERVOS] = {8, 10};

static volatile int servo_enable[NUM_SERVOS] = {0, 0};
static volatile int servo_num_ticks[NUM_SERVOS] = {BASE_TICKS, BASE_TICKS};


//Set servo as enabled or disabled. If disabled, stop pulsing
int sys_servo_enable(uint8_t channel, uint8_t enabled){
    if (enabled) {
      servo_enable[channel] = 1;
    } else {
      servo_enable[channel] = 0;
      gpio_clr(servo_port[channel], servo_pin[channel]);
    }
    return 0;
}

//Compute number of ticks based on servo angle
int sys_servo_set(uint8_t channel, uint8_t angle){
    // Compute num ticks before setting low
    // For 1 degree resolution, interrupts every 10 us
    // first need to wait 600 us = 6 ticks
    // every tick after that corresponds to angle
    // total 6 + angle ticks

    servo_num_ticks[channel] = BASE_TICKS + (angle/10);
    return 0;
}

//Returns whether or not servo is enabled
int servo_enabled(uint8_t channel) {
    return servo_enable[channel];
}

//Returns how many ticks for servo
int servo_ticks(uint8_t channel) {
    return servo_num_ticks[channel];
}