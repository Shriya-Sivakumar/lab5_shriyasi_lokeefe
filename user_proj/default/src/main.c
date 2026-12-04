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

#define ENCODER_TIMER 4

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
} user_encoder_t;

volatile user_encoder_t left_enc;
volatile user_encoder_t right_enc;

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

void pid_thread(UNUSED void *vargp) {
    // Initialize encoders and register call back functions
    left_enc.prev = STATE_0;
    left_enc.curr = STATE_0;
    left_enc.ticks = 0;
    left_enc.rpm = 0;
    right_enc.prev = STATE_0;
    right_enc.curr = STATE_0;
    right_enc.ticks = 0;
    right_enc.rpm = 0;
    printf("before register\n");
    
    

    while (1)
    {
        printf("left ticks %ld right ticks %ld\n", left_enc.ticks, right_enc.ticks);
        wait_until_next_period();
    }
}

void uart_thread(UNUSED void *vargp) {
    while (1) {
        printf("%lu,%lu\n", 50UL, left_enc.ticks);
        wait_until_next_period();
    }
    wait_until_next_period();
}

int main(UNUSED int argc, UNUSED char const *argv[])
{

    register_encoder_callback(LEFT_ENCODER, &encoder_callback_left);
    register_encoder_callback(RIGHT_ENCODER, &encoder_callback_right);

    thread_init(2, 256, NULL, 0);
    thread_create(&pid_thread, 1, 5, 20, NULL);

    thread_create(&uart_thread, 1, 5, 50, NULL);

    scheduler_start(1000);

    return RET_0349;
}
