/**
 * @file timer.c
 *
 * @brief Timer init and handler functions
 *
 * @date
 *
 * @author Shriya
 */

#include <unistd.h>
#include <timer.h>
#include <rcc.h>
#include <nvic.h>
#include <servok.h>
#include <gpio.h>

#define UNUSED __attribute__((unused))

/** @brief tim2_5 */
struct tim2_5 {
  volatile uint32_t cr1; /**< 00 Control Register 1 */
  volatile uint32_t cr2; /**< 04 Control Register 2 */
  volatile uint32_t smcr; /**< 08 Slave Mode Control */
  volatile uint32_t dier; /**< 0C DMA/Interrupt Enable */
  volatile uint32_t sr; /**< 10 Status Register */
  volatile uint32_t egr; /**< 14 Event Generation */
  volatile uint32_t ccmr[2]; /**< 18-1C Capture/Compare Mode */
  volatile uint32_t ccer; /**< 20 Capture/Compare Enable */
  volatile uint32_t cnt; /**< 24 Counter Register */
  volatile uint32_t psc; /**< 28 Prescaler Register */
  volatile uint32_t arr; /**< 2C Auto-Reload Register */
  volatile uint32_t reserved_1; /**< 30 */
  volatile uint32_t ccr[4]; /**< 34-40 Capture/Compare */
  volatile uint32_t reserved_2; /**< 44 */
  volatile uint32_t dcr; /**< 48 DMA Control Register */
  volatile uint32_t dmar; /**< 4C DMA address for full transfer Register */
  volatile uint32_t or; /**< 50 Option Register */
};

//timer base addresses on page 39 of reference manual
struct tim2_5* const timer_base[] = {(void *)0x0,   // N/A - Don't fill out
                                     (void *)0x0,   // N/A - Don't fill out
                                     (void *)0x40000000,    // TODO: fill out address for TIMER 2
                                     (void *)0x40000400,    // TODO: fill out address for TIMER 3
                                     (void *)0x40000800,    // TODO: fill out address for TIMER 4
                                     (void *)0x40000C00};   // TODO: fill out address for TIMER 5


#define RCC_CLK_TIM2_EN (1 << 0)
#define RCC_CLK_TIM3_EN (1 << 1)
#define RCC_CLK_TIM4_EN (1 << 2)
#define RCC_CLK_TIM5_EN (1 << 3)

#define TIMX_CR1_CEN (1 << 0)

#define TIMX_SR_UIF (1 << 0)
#define TIMX_DIER_UIE (1 << 0)

// Servo stuff
#define NUM_SERVOS 2
#define SERVO_TIMER 2
#define TOTAL_SERVO_TICKS 200 //1 tick per 100 us -> 200 ticks per 20 ms
static const gpio_port servo_port[NUM_SERVOS] = {GPIO_A, GPIO_B};
static const uint8_t servo_pin[NUM_SERVOS] = {8, 10};

static int num_ticks = 0;

void timer_init(int timer, uint32_t prescalar, uint32_t period) {
    struct tim2_5 *time = timer_base[timer];
    struct rcc_reg_map *rcc = RCC_BASE;

    //Enable timer in RCC
    if (timer == 2) {
        rcc->apb1_enr |= RCC_CLK_TIM2_EN;
    } else if (timer == 3) {
        rcc->apb1_enr |= RCC_CLK_TIM3_EN;
    } else if (timer == 4) {
        rcc->apb1_enr |= RCC_CLK_TIM4_EN;
    } else if (timer == 5) {
        rcc->apb1_enr |= RCC_CLK_TIM5_EN;
    }

    // Set prescalar
    time->psc = prescalar-1;

    // Set period
    time->arr = period-1;

    // // Enable interrupts
    // time->dier |= TIMX_DIER_UIE;


    // // Enable interrupt in NVIC
    // if (timer == 2) {
    //     nvic_irq(28, IRQ_ENABLE);
    // } else if (timer == 3) {
    //     nvic_irq(29, IRQ_ENABLE);
    // } else if (timer == 4) {
    //     nvic_irq(30, IRQ_ENABLE);
    // } else if (timer == 5) {
    //     nvic_irq(50, IRQ_ENABLE);
    // }

    //Enable counter
    time->cr1 |= TIMX_CR1_CEN;

}

void timer_disable(int timer) {
    struct rcc_reg_map *rcc = RCC_BASE;

    //Disable timer in RCC
    if (timer == 2) {
        rcc->apb1_enr &= ~RCC_CLK_TIM2_EN;
    } else if (timer == 3) {
        rcc->apb1_enr &= ~RCC_CLK_TIM3_EN;
    } else if (timer == 4) {
        rcc->apb1_enr &= ~RCC_CLK_TIM4_EN;
    } else if (timer == 5) {
        rcc->apb1_enr &= ~RCC_CLK_TIM5_EN;
    }
}

void timer_clear_interrupt_bit(int timer) {
    struct tim2_5 *time = timer_base[timer];
    time->sr &= ~TIMX_SR_UIF;
}


void timer_irq_handler() {
    // Clear interrupt bit
    timer_clear_interrupt_bit(SERVO_TIMER);
    num_ticks = (num_ticks + 1) % TOTAL_SERVO_TICKS;

    for (int i = 0; i < NUM_SERVOS; i++) {
        if (servo_enabled(i)) {
            if (num_ticks <= servo_ticks(i)) {
                gpio_set(servo_port[i], servo_pin[i]);
            } else {
                gpio_clr(servo_port[i], servo_pin[i]);
            }
        }
    }
}