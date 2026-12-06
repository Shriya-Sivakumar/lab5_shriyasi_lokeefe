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
#define MAX_MOTOR_SPEED 60
#define MIN_MOTOR_SPEED 0
 
#define MAX_MOTOR_RPM 250
#define MIN_MOTOR_RPM 40
 
#define FREQ 100 // 10 ms per tick
#define PID_T 5
#define UART_T 10
#define DUTY_CYC 50
 
// Change this after measuring
#define TICKS_PER_REV_LEFT 1360
#define TICKS_PER_REV_RIGHT 1360
 
#define ITERM_CLAMP 20000
#define IERROR_CLAMP 50 //rpm
 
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
 
volatile float k_p = 0.5;
volatile float k_i = 0.04;
volatile float k_d = 0.04;
 
volatile int32_t target_rpm = 100;
volatile int32_t target_dc_left; 
volatile int32_t target_dc_right;
 
 
uint32_t left_rpm_bracket[13] = {0, 38, 112, 166, 198, 223, 241, 251, 270, 278, 288, 292, 293};
uint32_t right_rpm_bracket[13] = {0, 35, 103, 150, 185, 212, 232, 245, 264, 274, 280, 290, 295};
 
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
    target_rpm += 10;
    if (target_rpm > MAX_MOTOR_RPM) {
        target_rpm = MAX_MOTOR_RPM;
    } 
}
 
void button2_callback() {
    target_rpm -= 10;
    if (target_rpm < MIN_MOTOR_RPM) {
        target_rpm = MIN_MOTOR_RPM;
    } 
}
 
uint32_t rpm_left_bracket_idx(uint32_t rpm) {
    for (int i = 0; i < 13; i++) {
        if (rpm < left_rpm_bracket[i]) {
            return i;
        }
    }
    return 12;
}
 
uint32_t rpm_right_bracket_idx(uint32_t rpm) {
    for (int i = 0; i < 13; i++) {
        if (rpm < right_rpm_bracket[i]) {
            return i;
        }
    }
    return 12;
}
 
 
uint32_t rpm_to_duty_table_left(uint32_t rpm) {
    if (rpm == 0) {
        return 0;
    } else if (rpm <= 38) {
        return 10;
    } else if (rpm <= 112) {
        return 15;
    } else if (rpm <= 166) {
        return 20;
    } else if (rpm <= 198) {
        return 25;
    } else if (rpm <= 223) {
        return 30;
    } else if (rpm <= 241) {
        return 35;
    } else if (rpm <= 251) {
        return 40;
    } else if (rpm <= 270) {
        return 50;
    } else if (rpm <= 278) {
        return 60;
    } else if (rpm <= 288) {
        return 70;
    } else if (rpm <= 292) {
        return 80;
    } else if (rpm <= 293) {
        return 90;
    } else {
        return 100;
    }
}
 
uint32_t rpm_to_duty_table_right(uint32_t rpm) {
    if (rpm == 0) {
        return 0;
    } else if (rpm <= 35) {
        return 10;
    } else if (rpm <= 103) {
        return 15;
    } else if (rpm <= 150) {
        return 20;
    } else if (rpm <= 185) {
        return 25;
    } else if (rpm <= 212) {
        return 30;
    } else if (rpm <= 232) {
        return 35;
    } else if (rpm <= 245) {
        return 40;
    } else if (rpm <= 264) {
        return 50;
    } else if (rpm <= 274) {
        return 60;
    } else if (rpm <= 280) {
        return 70;
    } else if (rpm <= 290) {
        return 80;
    } else if (rpm <= 295) {
        return 90;
    } else {
        return 100;
    }
}
 
uint32_t rpm_to_duty_left(uint32_t rpm) {
    uint32_t rpm_high_idx = rpm_left_bracket_idx(rpm);
    uint32_t rpm_high = left_rpm_bracket[rpm_high_idx];
    uint32_t rpm_low;
    if (rpm_high_idx == 0) {
        return 0;
    } else {
        rpm_low = left_rpm_bracket[rpm_high_idx - 1];
    }

    uint32_t duty_high = rpm_to_duty_table_left(rpm_high);
    uint32_t duty_low = rpm_to_duty_table_left(rpm_low);
 
    //interpolate
    uint32_t dc = duty_low + (((rpm - rpm_low)*(duty_high - duty_low))/(rpm_high - rpm_low));
    return dc;
}
 
uint32_t rpm_to_duty_right(uint32_t rpm) {
    uint32_t rpm_high_idx = rpm_right_bracket_idx(rpm);
    uint32_t rpm_high = right_rpm_bracket[rpm_high_idx];
    uint32_t rpm_low;
    if (rpm_high_idx == 0) {
        return 0;
    } else {
        rpm_low = right_rpm_bracket[rpm_high_idx - 1];
    }
 
    uint32_t duty_high = rpm_to_duty_table_right(rpm_high);
    uint32_t duty_low = rpm_to_duty_table_right(rpm_low);
 
    //interpolate
    uint32_t dc = duty_low + (((rpm - rpm_low)*(duty_high - duty_low))/(rpm_high - rpm_low));
    return dc;
}
 
 
uint32_t measured_duty_left = 0;
uint32_t measured_duty_right = 0;
 
int32_t new_dc_left = 0;
int32_t new_dc_right = 0;
 
volatile int32_t left_e=0;
volatile int32_t right_e=0;
 
// P, I, D terms stored x1000 (e.g. 0.040 is stored as 40) so they
// can be printed with 3 decimals using only %ld
volatile int32_t left_p = 0, left_i_term = 0, left_d = 0;
volatile int32_t right_p = 0, right_i_term = 0, right_d = 0;
 
// Float -> integer thousandths, rounded (0.04 -> 40, -1.5 -> -1500)
int32_t milli(float x) {
    return (int32_t)(x * 1000.0f + (x < 0 ? -0.5f : 0.5f));
}
 
// Writes a x1000 value as "[-]W.FFF" using only integer formatting
void fmt3(char *buf, size_t n, int32_t v) {
    const char *sign = "";
    if (v < 0) {
        sign = "-";
        v = -v;
    }
    snprintf(buf, n, "%s%ld.%03ld", sign, v / 1000, v % 1000);
}
 
void pid_thread(UNUSED void *vargp) {
 
    target_dc_left = rpm_to_duty_left(target_rpm);
    target_dc_right = rpm_to_duty_right(target_rpm);
    // Initialize encoders and register call back functions
    left_enc.prev = STATE_0;
    left_enc.curr = STATE_0;
    left_enc.ticks = 0;
    left_enc.rpm = 0;
    left_enc.duty_cycle = target_dc_left;
    right_enc.prev = STATE_0;
    right_enc.curr = STATE_0;
    right_enc.ticks = 0;
    right_enc.rpm = 0;
    right_enc.duty_cycle = target_dc_right;
 
    motor_set(LEFT_MOTOR, left_enc.duty_cycle, MOTOR_FORWARD);
    motor_set(RIGHT_MOTOR, right_enc.duty_cycle, MOTOR_FORWARD);
 
    //printf("before register\n");
 
    int32_t left_e_prev = 0;
    int32_t right_e_prev = 0;
 
    int32_t left_i = 0;
    int32_t right_i = 0;
 
    int32_t left_dt = 0;
    int32_t right_dt = 0;
 
    float pid_left = 0;
    float pid_right = 0;
    
 
    while (1)
    {
        uint32_t rpm_left = ((left_enc.ticks*60.*FREQ)/(TICKS_PER_REV_LEFT*PID_T));
        uint32_t rpm_right = ((right_enc.ticks*60.*FREQ)/(TICKS_PER_REV_RIGHT*PID_T));
        //printf("lt: %lu\n", left_enc.ticks);
        //printf("rt: %lu\n", right_enc.ticks);
 
        left_enc.ticks = 0;
        right_enc.ticks = 0;
        left_enc.rpm = rpm_left;
        right_enc.rpm = rpm_right;
 
        // printf("left: %lu,%lu,%ld\n", rpm_left, measured_duty_left, duty_cycle);
        // printf("right: %lu,%lu,%ld\n", rpm_right, measured_duty_right, duty_cycle);
 
        left_e = target_rpm - (int32_t)left_enc.rpm;
        right_e = target_rpm - (int32_t)right_enc.rpm;
 
        if (left_e <= IERROR_CLAMP && left_e >= -IERROR_CLAMP) {
            left_i += left_e;
            if (left_i > ITERM_CLAMP) {
                left_i = ITERM_CLAMP;
            } else if (left_i < -ITERM_CLAMP) {
                left_i = -ITERM_CLAMP;
            }
        }
 
        if (right_e <= IERROR_CLAMP && right_e >= -IERROR_CLAMP) {
            right_i += right_e;
            if (right_i > ITERM_CLAMP) {
                right_i = ITERM_CLAMP;
            } else if (right_i < -ITERM_CLAMP) {
                right_i = -ITERM_CLAMP;
            }
        }
        
 
        left_dt = left_e - left_e_prev;
        right_dt = right_e - right_e_prev;
 
        left_e_prev = left_e;
        right_e_prev = right_e;
 
        pid_left = k_p*left_e + k_i*left_i + k_d*left_dt;
        pid_right = k_p*right_e + k_i*right_i + k_d*right_dt;
 
        // LCD vals
        left_p = milli(k_p*left_e);
        left_i_term = milli(k_i*left_i);
        left_d = milli(k_d*left_dt);
        right_p = milli(k_p*right_e);
        right_i_term = milli(k_i*right_i);
        right_d = milli(k_d*right_dt);
 
        new_dc_left = (int32_t)(left_enc.duty_cycle+pid_left);
        new_dc_right = (int32_t)(right_enc.duty_cycle+pid_right);
 
        if (new_dc_left > MAX_MOTOR_SPEED) {
            new_dc_left = MAX_MOTOR_SPEED;
        } else if (new_dc_left < MIN_MOTOR_SPEED) {
            new_dc_left = MIN_MOTOR_SPEED;
        }
 
        if (new_dc_right > MAX_MOTOR_SPEED) {
            new_dc_right = MAX_MOTOR_SPEED;
        } else if (new_dc_right < MIN_MOTOR_SPEED) {
            new_dc_right = MIN_MOTOR_SPEED;
        }
 
        // motor_set(LEFT_MOTOR, duty_cycle, MOTOR_FORWARD);
        // motor_set(RIGHT_MOTOR, duty_cycle, MOTOR_FORWARD);
 
        motor_set(LEFT_MOTOR, new_dc_left, MOTOR_FORWARD);
        motor_set(RIGHT_MOTOR, new_dc_right, MOTOR_FORWARD);
 
        //printf("%lu,%lu\n", measured_duty_left, measured_duty_right);
 
        wait_until_next_period();
    }
}
 
void uart_thread(UNUSED void *vargp) {
    while (1) {
        printf("%lu,%lu,%lu,%ld\n", target_rpm, left_enc.rpm, right_enc.rpm, (int32_t)(k_p*100));
        wait_until_next_period();
    }
}
 
uint32_t current_LCD_disp = 0;
 
void lcd_thread(UNUSED void *vargp) {
    char line[17]; // 16 characters per LCD row + null terminator
    char p[12], i[12], d[12];
    lcd_driver_init();
    while (1) {
 
        if(current_LCD_disp == 0){
            current_LCD_disp = 1;
            lcd_clear();
            fmt3(p, sizeof(p), left_p);
            fmt3(i, sizeof(i), left_i_term);
            fmt3(d, sizeof(d), left_d);
            snprintf(line, sizeof(line), "LE:%ld P%s", left_e, p);
            lcd_set_cursor(0, 0);
            lcd_print(line);
            snprintf(line, sizeof(line), "I%s D%s", i, d);
            lcd_set_cursor(1, 0);
            lcd_print(line);
 
        } else {
            current_LCD_disp = 0;
            lcd_clear();
            fmt3(p, sizeof(p), right_p);
            fmt3(i, sizeof(i), right_i_term);
            fmt3(d, sizeof(d), right_d);
            snprintf(line, sizeof(line), "RE:%ld P%s", right_e, p);
            lcd_set_cursor(0, 0);
            lcd_print(line);
            snprintf(line, sizeof(line), "I%s D%s", i, d);
            lcd_set_cursor(1, 0);
            lcd_print(line);
        }
 
        wait_until_next_period();
    }
}
 
 
int main(UNUSED int argc, UNUSED char const *argv[])
{
 
    register_encoder_callback(LEFT_ENCODER, &encoder_callback_left);
    register_encoder_callback(RIGHT_ENCODER, &encoder_callback_right);
 
    register_button_callback(BUTTON1, &button1_callback);
    register_button_callback(BUTTON2, &button2_callback);
 
    thread_init(3, 256, NULL, 0);
 
    if (thread_create(&pid_thread, 1, 2, PID_T, NULL) == -1) {
        printf("failed to create pid thread\n");
    }
 
    if (thread_create(&uart_thread, 2, 2, UART_T, NULL) == -1) {
        printf("failed to create uart thread\n");
    }
 
    if (thread_create(&lcd_thread, 3, 10, 200, NULL) == -1) {
        printf("failed to create lcd thread\n");
    }
 
    scheduler_start(FREQ); //2 milliseconds per tick
 
    return RET_0349;
}