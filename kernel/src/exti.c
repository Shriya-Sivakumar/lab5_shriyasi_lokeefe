#include <exti.h>
#include <gpio.h>
#include <printk.h>
#include <rcc.h>

#include <gpio.h>
#include <nvic.h>
#include <encoder.h>
#include <button.h>

/** @brief EXTI register map. */
struct exti
{
    volatile uint32_t imr;   /**< 00 Interrupt Mask Register */
    volatile uint32_t emr;   /**< 04 Event Mask Register */
    volatile uint32_t rtsr;  /**< 08 Rising trigger Selection */
    volatile uint32_t ftsr;  /**< 0C Falling trigger Selection */
    volatile uint32_t swier; /**< 10 Software Interrupt Event Register */
    volatile uint32_t pr;    /**< 14 Pending Register */
};

/** @brief System Config register map. */
struct syscfg
{
    volatile uint32_t memrmp;  /**< 00 Memory Remap */
    volatile uint32_t pmc;     /**< 04 Peripheral mode configuration */
    volatile uint32_t exti[4]; /**< 08-14 External interrupt configuration */
    volatile uint32_t cmpcr;   /**< 20 Compensation cell control */
};

#define EXTI_BASE (struct exti *)0x40013C00
#define SYSCFG_BASE (struct syscfg *)0x40013800

#define BITS_PER_EXTI 4

#define RCC_APB2_SYSCFG_EN (1 << 14)

#define BUTTON1_CHANNEL 5

static uint32_t irq_from_channel(uint32_t channel){
    if(channel == 0){
        return 6;
    }else if(channel == 1){
        return 7;
    }else if(channel == 2){
        return 8;
    }else if(channel == 3){
        return 9;
    }else if(channel == 4){
        return 10;
    }else if(channel <= 9){
        return 23;
    }else if(channel <= 15){
        return 40;
    }

    return __UINT32_MAX__;
}

void enable_exti(gpio_port port, uint32_t channel, uint32_t edge)
{
    struct exti *exti_r = EXTI_BASE;
    struct syscfg *syscfg_r = SYSCFG_BASE;
    struct rcc_reg_map *rcc_r = RCC_BASE;

    uint32_t EXTICR_x = channel/BITS_PER_EXTI;
    uint32_t EXTI_x = channel%BITS_PER_EXTI;
    

    //defining edge as 1=rising, 2 = falling, 3=rising/falling
    exti_r->imr |= 0b1<<channel;
    exti_r->emr |= 0b1<<channel;
    if (edge == RISING_EDGE || edge == RISING_FALLING_EDGE){
        exti_r->rtsr |= 0b1<<channel;
    }
    if (edge == FALLING_EDGE || edge == RISING_FALLING_EDGE){
        exti_r->ftsr |= 0b1<<channel;
    }
    rcc_r->apb2_enr |= RCC_APB2_SYSCFG_EN;
    syscfg_r->exti[EXTICR_x] |= port<<(BITS_PER_EXTI*EXTI_x);

    

    nvic_irq(irq_from_channel(channel), IRQ_ENABLE);

    
}

void disable_exti(uint32_t channel)
{
    struct exti *exti_r = EXTI_BASE;
    struct syscfg *syscfg_r = SYSCFG_BASE;

    uint32_t EXTICR_x = channel/4;
    uint32_t EXTI_x = channel%4;

    exti_r->imr  &= ~((0b1)<<channel);
    exti_r->emr  &= ~((0b1)<<channel);
    exti_r->rtsr &= ~((0b1)<<channel);
    exti_r->ftsr &= ~((0b1)<<channel);
    syscfg_r->exti[EXTICR_x] &= ~(0b1111<<(BITS_PER_EXTI*EXTI_x));

    nvic_irq(irq_from_channel(channel), IRQ_DISABLE);
}

void exti_clear_pending_bit(uint32_t channel)
{
    struct exti *exti_r = EXTI_BASE;
    exti_r->pr = 0b1<<channel;
}

// Note: Add your IRQ handlers here
void exti59_irq_handler() {
    struct exti *exti_r = EXTI_BASE;
    if (exti_r->pr & 0b1<<BUTTON1_CHANNEL) {
        button1_irq_handler();
    } else {
        encoder_irq_handler_left();
    }
}