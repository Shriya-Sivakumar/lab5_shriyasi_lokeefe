/** @file main.c
 *
 *  @brief  Lab 5 Fall 2024
 */
#include <349_lib.h>
#include <349_peripheral.h>
#include <349_threads.h>
#include <stdio.h>
#include <stdbool.h>


//These are arbitrary may need to change with experimentation
#define MAX_MOTOR_SPEED 100
#define MIN_MOTOR_SPEED 0

#define K_P 1
#define K_I 0
#define K_D 0

#define FREQ 100
#define PID_T 20
#define DUTY_CYC 90

// Change this after measuring
#define TICKS_PER_REV_LEFT 1360
#define TICKS_PER_REV_RIGHT 1360

#define UNUSED __attribute__((unused))

typedef enum encoder_state
{
    STATE_0 = 0,
    STATE_1 = 1,
    STATE_2 = 3,
    STATE_3 = 2
} encoder_state_t; 

typedef struct user_encoder 
{
    encoder_state_t prev;
    encoder_state_t curr;
    uint32_t ticks;
    uint32_t rpm;
    uint32_t duty_cycle;
} user_encoder_t;

volatile user_encoder_t left_enc;
volatile user_encoder_t right_enc;

volatile int32_t k_p = 1;
volatile int32_t k_i = 0;
volatile int32_t k_d = 0;

//test

void encoder_callback_left(uint32_t encoder_A, uint32_t encoder_B) {
    left_enc.prev = left_enc.curr;
    encoder_state_t state = (encoder_state_t)((encoder_A << 1)|encoder_B);
    left_enc.curr = state;
    left_enc.ticks = left_enc.ticks + 1;
    // uint32_t bits_flipped = ((uint32_t)state)^((uint32_t)left->prev);
    // if (bits_flipped != 1 && bits_flipped != 2) {
        
    // }
    return;
}

void encoder_callback_right(uint32_t encoder_A, uint32_t encoder_B) {
    right_enc.prev = right_enc.curr;
    encoder_state_t state = (encoder_state_t)((encoder_A << 1)|encoder_B);
    right_enc.curr = state;
    right_enc.ticks = right_enc.ticks + 1;
    return;
}

/** @brief change these call back functions to 
 * increase and decrease speed for final, this is just
 * to help with tuning pid.
 */

void button1_callback() {
    k_d += 1;
}

void button2_callback() {
    k_d -= 1;
}

uint32_t rpm_to_duty(uint32_t rpm) {
    return 2.33*rpm - 70;
}

uint32_t measured_duty_left = 0;
uint32_t measured_duty_right = 0;

void pid_thread(UNUSED void *vargp) {
    // Initialize encoders and register call back functions
    left_enc.prev = STATE_0;
    left_enc.curr = STATE_0;
    left_enc.ticks = 0;
    left_enc.rpm = 0;
    left_enc.duty_cycle = DUTY_CYC;
    right_enc.prev = STATE_0;
    right_enc.curr = STATE_0;
    right_enc.ticks = 0;
    right_enc.rpm = 0;
    right_enc.duty_cycle = DUTY_CYC;

    motor_set(LEFT_MOTOR, DUTY_CYC, MOTOR_FORWARD);
    motor_set(RIGHT_MOTOR, DUTY_CYC, MOTOR_FORWARD);

    //printf("before register\n");

    int32_t left_i = 0;
    int32_t right_i = 0;

    int32_t left_e_prev = 0;
    int32_t right_e_prev = 0;


    int32_t left_dt = 0;
    int32_t right_dt = 0;

    int32_t pid_left = 0;
    int32_t pid_right = 0;

    int32_t new_dc_left = 0;
    int32_t new_dc_right = 0;
    

    while (1)
    {
        uint32_t rpm_left = ((left_enc.ticks*60.*FREQ)/(TICKS_PER_REV_LEFT*PID_T));
        uint32_t rpm_right = ((right_enc.ticks*60.*FREQ)/(TICKS_PER_REV_RIGHT*PID_T));
        //printf("lt: %lu\n", left_enc.ticks);
        //printf("rt: %lu\n", right_enc.ticks);

        //printf("lt: %lu ", rpm_left);
        //printf("rt: %lu\n", rpm_right);
        left_enc.ticks = 0;
        right_enc.ticks = 0;
        left_enc.rpm = rpm_left;
        right_enc.rpm = rpm_right;
        
        measured_duty_left = rpm_to_duty(left_enc.rpm);
        measured_duty_right = rpm_to_duty(right_enc.rpm);

        int32_t left_e = left_enc.duty_cycle - measured_duty_left;
        int32_t right_e = right_enc.duty_cycle - measured_duty_right;

        left_i += left_e;
        right_i += right_e;

        left_dt = left_e - left_e_prev;
        right_dt = right_e - right_e_prev;

        left_e_prev = left_e;
        right_e_prev = right_e;

        pid_left = k_p*left_e + k_i*left_i + k_d*left_dt;
        pid_right = k_p*right_e + k_i*right_i + k_d*right_dt;

        new_dc_left = left_enc.duty_cycle+pid_left;
        new_dc_right = right_enc.duty_cycle+pid_right;

        if (new_dc_left > 100) {
            new_dc_left = 100;
        } else if (new_dc_left < 0) {
            new_dc_left = 0;
        }

        if (new_dc_right > 100) {
            new_dc_right = 100;
        } else if (new_dc_right < 0) {
            new_dc_right = 0;
        }

        motor_set(LEFT_MOTOR, new_dc_left, MOTOR_FORWARD);
        motor_set(RIGHT_MOTOR, new_dc_right, MOTOR_FORWARD);

        //printf("%lu,%lu\n", measured_duty_left, measured_duty_right);

        wait_until_next_period();
    }
}

void uart_thread(UNUSED void *vargp) {
    while (1) {
        printf("%lu,%lu\n", measured_duty_left, measured_duty_right);
        wait_until_next_period();
    }
}


int main(UNUSED int argc, UNUSED char const *argv[])
{

    register_encoder_callback(LEFT_ENCODER, &encoder_callback_left);
    register_encoder_callback(RIGHT_ENCODER, &encoder_callback_right);

    register_button_callback(BUTTON1, &button1_callback);
    register_button_callback(BUTTON2, &button2_callback);

    thread_init(2, 256, NULL, 0);
    thread_create(&pid_thread, 1, 5, PID_T, NULL); // 40 ms per period

    thread_create(&uart_thread, 2, 5, PID_T, NULL);

    scheduler_start(FREQ); //2 milliseconds per tick

    return RET_0349;
}
