/**
* @file systick.c
*
* @brief Functions to initialize and Systick timer and 
        handle interrupts
*
* @date
*
* @author Shriya
*/

#include <unistd.h>
#include <systick.h>
#include <syscall_thread.h>
#include <assert.h>

#define UNUSED __attribute__((unused))

/** @brief SysTick register map */
struct stk_reg_map {
    volatile uint32_t STK_CTRL; /** Control and Status Register */
    volatile uint32_t STK_LOAD; /** Reload value register */
    volatile uint32_t STK_VAL;  /** Current value register */
    volatile uint32_t STK_CALIB;/** Calibration value register */
};

/** @brief Base address for SysTick timer (STK)*/
#define STK_BASE (struct stk_reg_map *) 0xe000e010

#define STK_ENABLE (1 << 0)
#define STK_TICKINT (1 << 1)
#define STK_CLKSOURCE (1 << 2)

static volatile uint32_t count;

void systick_init(uint32_t frequency) {
    assert(frequency != 0);
    struct stk_reg_map *stk = STK_BASE;

    // Enable counter
    stk->STK_CTRL |= STK_ENABLE;

    // Enable interrupt
    stk->STK_CTRL |= STK_TICKINT;
    
    // Reload every millisecond with 2MHz clock
    stk->STK_LOAD = (2000000/frequency)-1; 

}

void systick_delay(uint32_t ticks) {
    uint32_t start = systick_get_ticks();
    // Adjusted for overflow wrap around
    while ((systick_get_ticks() - start) <= ticks);
}

uint32_t systick_get_ticks() {
    return sys_get_time();
}

void systick_c_handler() {
    incr_global_ticks();
    update_tcb_lists();
    run_scheduler();
}