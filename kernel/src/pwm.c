#include <printk.h>
#include <pwm.h>
#include <rcc.h>
#include <unistd.h>
#include <nvic.h>

/** @brief TIM1 register map */
struct tim1 {
    volatile uint32_t cr1;     /**< 00 Control Register 1 */
    volatile uint32_t cr2;     /**< 04 Control Register 2 */
    volatile uint32_t smcr;    /**< 08 Slave Mode Control */
    volatile uint32_t dier;    /**<*< 0C DMA/Interrupt Enable */
    volatile uint32_t sr;      /**< 10 Status Register */
    volatile uint32_t egr;     /**< 14 Event Generation */
    volatile uint32_t ccmr[2]; /**< 18-1C Capture/Compare Mode */
    volatile uint32_t ccer;    /**< 20 Capture/Compare Enable */
    volatile uint32_t cnt;     /**< 24 Counter Register */
    volatile uint32_t psc;     /**< 28 Prescaler Register */
    volatile uint32_t arr;     /**< 2C Auto-Reload Register */
    volatile uint32_t rcr;     /**< 30 Repetition Counter Register */
    volatile uint32_t ccr[4];  /**< 34-40 Capture/Compare */
    volatile uint32_t bdtr;    /**< 44 Break and Dead-Time Register */
    volatile uint32_t dcr;     /**< 48 DMA Control Register */
    volatile uint32_t dmar;    /**< 4C DMA address for full transfer Register */
};

/** @brief TIM2-5 register map */
struct tim2_5 {
    volatile uint32_t cr1;        /**< 00 Control Register 1 */
    volatile uint32_t cr2;        /**< 04 Control Register 2 */
    volatile uint32_t smcr;       /**< 08 Slave Mode Control */
    volatile uint32_t dier;       /**< 0C DMA/Interrupt Enable */
    volatile uint32_t sr;         /**< 10 Status Register */
    volatile uint32_t egr;        /**< 14 Event Generation */
    volatile uint32_t ccmr[2];    /**< 18-1C Capture/Compare Mode */
    volatile uint32_t ccer;       /**< 20 Capture/Compare Enable */
    volatile uint32_t cnt;        /**< 24 Counter Register */
    volatile uint32_t psc;        /**< 28 Prescaler Register */
    volatile uint32_t arr;        /**< 2C Auto-Reload Register */
    volatile uint32_t reserved_1; /**< 30 */
    volatile uint32_t ccr[4];     /**< 34-40 Capture/Compare */
    volatile uint32_t reserved_2; /**< 44 */
    volatile uint32_t dcr;        /**< 48 DMA Control Register */
    volatile uint32_t dmar; /**< 4C DMA address for full transfer Register */
    volatile uint32_t or ;  /**< 50 Option Register */
};

uint8_t IS_COMP = 0;

#define TIM1_BASE (struct tim1 *) -1 // TODO: fill out address for TIMER 1

#define TIMX_DIER_UIE (1 << 0)
#define TIMX_OC1M (6 << 4) // PWM mode 1
#define TIMX_OC1M_0 (1 << 4)
#define TIMX_OC2M (6 << 12) // PWM mode 1
#define TIMX_OC2M_0 (1 << 12)
#define TIMX_OC1PE (1 << 3) // preload register
#define TIMX_OC2PE (1 << 11) // preload register
#define TIMX_ARPE (1 << 7)
#define TIMX_CC1E (1 << 0)
#define TIMX_CC2E (1 << 4)
#define TIMX_UG (1 << 0)


struct tim2_5* const timer_base_pwm[] = {(void *)0x0,   // N/A - Don't fill out
                                     (void *)0x0,   // N/A - Don't fill out
                                     (void *)0x40000000,    // TODO: fill out address for TIMER 2
                                     (void *)0x40000400,    // TODO: fill out address for TIMER 3
                                     (void *)0x40000800,    // TODO: fill out address for TIMER 4
                                     (void *)0x40000C00};   // TODO: fill out address for TIMER 5

void timer_start_pwm(uint32_t period, uint32_t duty_cycle, uint32_t timer, uint32_t channel) {

    struct tim2_5 *time = timer_base_pwm[timer];

    //Disable NVIC
    if (timer == 2) {
        nvic_irq(28, IRQ_DISABLE);
    } else if (timer == 3) {
        nvic_irq(29, IRQ_DISABLE);
    } else if (timer == 4) {
        nvic_irq(30, IRQ_DISABLE);
    } else if (timer == 5) {
        nvic_irq(50, IRQ_DISABLE);
    }

    //Disable interrupt
    time->dier &= ~TIMX_DIER_UIE;

    // Set period again?
    time->arr = period-1;

    // Set duty cycle
    time->ccr[channel-1] = duty_cycle;

    // Set pwm mode and enable preload register and output channel
    if (channel == 1) {
        time->ccmr[0] &= ~TIMX_OC1M_0;
        time->ccmr[0] |= TIMX_OC1M;
        time->ccmr[0] |= TIMX_OC1PE;
        time->ccer |= TIMX_CC1E;
    } else {
        time->ccmr[0] &= ~TIMX_OC2M_0;
        time->ccmr[0] |= TIMX_OC2M;
        time->ccmr[0] |= TIMX_OC2PE;
        time->ccer |= TIMX_CC2E;
    }

    // Auto-reload preload register
    time->cr1 |= TIMX_ARPE;

    // Enable all registers
    time->egr |= TIMX_UG;

    return;
}

void timer_disable_pwm(uint32_t timer, uint32_t channel) {
    struct tim2_5 *time = timer_base_pwm[timer];
    time->ccr[channel-1] = 0;
    if (channel == 1) {
        time->ccer &= ~TIMX_CC1E;
        time->ccmr[0] |= TIMX_OC1PE;
    } else {
        time->ccer &= ~TIMX_CC2E;
        time->ccmr[0] |= TIMX_OC2PE;
    }
    return;
}

void timer_set_duty_cycle(uint32_t timer, uint32_t channel, uint32_t duty_cycle) {
    struct tim2_5 *time = timer_base_pwm[timer];
    time->ccr[channel-1] = duty_cycle;

    //enable preload register
    if (channel == 1) {
        time->ccmr[0] |= TIMX_OC1PE;
    } else {
        time->ccmr[0] |= TIMX_OC2PE;
    }
    return;
}

