/**
 * @file i2c.c
 *
 * @brief I2C
 *
 * @date
 *
 * @author Shriya, Lachlan
 */

#include <unistd.h>

#include <gpio.h>
#include <i2c.h>
#include <rcc.h>

/** @brief The I2C register map. */
struct i2c_reg_map
{
    volatile uint32_t CR1;   /**< control register 1 */
    volatile uint32_t CR2;   /**< control register 2 */
    volatile uint32_t OAR1;  /**< own address register 1 */
    volatile uint32_t OAR2;  /**< own address register 2 */
    volatile uint32_t DR;    /**< data register */
    volatile uint32_t SR1;   /**< status register 1 */
    volatile uint32_t SR2;   /**< status register 2 */
    volatile uint32_t CCR;   /**< clock control register */
    volatile uint32_t TRISE; /**< TRISE register */
    volatile uint32_t FLTR;  /**< FLTR register */
};

#define I2C1_BASE (struct i2c_reg_map *)0x40005400

#define I2C_CLOCK_EN (1 << 21)
#define I2C_FREQ (16u << 0) // 16 mega hertz, same as uart
#define I2C_TRISE_VAL 17u   // for 16 MHz PCLK1, standard mode (confirm against RM0368's TRISE bit width)
#define I2C_PE (1 << 0)
#define I2C_OAR1_MUST_BE_SET (1 << 14)

#define I2C_START (1 << 8)
#define I2C_STOP (1 << 9)
#define I2C_SB (1 << 0)

#define I2C_TxE (1 << 7)
#define I2C_BTF (1 << 2)
#define I2C_ACK (1 << 10)
#define I2C_ADDR (1 << 1)

#define APB1_CLK_HZ 16000000u

void i2c_master_init(uint16_t clk)
{

    struct rcc_reg_map *rcc = RCC_BASE;
    struct i2c_reg_map *i2c = I2C1_BASE;

    gpio_init(GPIO_B, 8u, MODE_ALT, OUTPUT_OPEN_DRAIN,
              OUTPUT_SPEED_LOW, PUPD_NONE, ALT4);
    gpio_init(GPIO_B, 9u, MODE_ALT, OUTPUT_OPEN_DRAIN,
              OUTPUT_SPEED_LOW, PUPD_NONE, ALT4);

    rcc->apb1_enr |= I2C_CLOCK_EN;
    i2c->CR2 |= I2C_FREQ;

    uint32_t ccr_val = APB1_CLK_HZ / (2u * clk * 1000);
    i2c->CCR &= ~(0xFFFF);
    i2c->CCR |= (ccr_val & 0xFFF);
    i2c->TRISE = (I2C_TRISE_VAL & 0x3F);
    i2c->OAR1 |= I2C_OAR1_MUST_BE_SET;

    i2c->CR1 |= I2C_PE;

    return;
}

void i2c_master_start()
{

    struct i2c_reg_map *i2c = I2C1_BASE;

    i2c->CR1 |= I2C_START;
    while ((i2c->SR1 & I2C_SB) == 0) {
        // looping yayyy
    }
    // printk("i2c started...\n");
    return;
}

void i2c_master_stop()
{

    struct i2c_reg_map *i2c = I2C1_BASE;

    i2c->CR1 |= I2C_STOP;
    while ((i2c->CR1 & I2C_STOP) != 0) {
        // wait for hardware to clear STOP — confirms the Stop condition completed
    }
    // printk("i2c stopped...\n");
    return;
}

int i2c_master_write(uint8_t *buf, uint16_t len, uint8_t slave_addr)
{
    i2c_master_start();

    struct i2c_reg_map *i2c = I2C1_BASE;

    //Send address
    uint8_t addr_wr = (slave_addr << 1); //Pad with write bit
    i2c->DR = addr_wr;
    i2c->CR1 |= I2C_ACK;
    while ((i2c->SR1 & I2C_ADDR) == 0) {
        // Wait for EV6
    }
    // printk("got EV6");

    (void)i2c->SR2; //Read SR2 to clear ADDR
    // printk("i2c->SR2: %x\n", i2c->SR2);

    while ((i2c->SR1 & I2C_TxE) == 0) {
        // Wait for EV8_1
    }

    //Send Data;
    for (int i = 0; i < len; i++) {
        // printk("writing %b", buf[i]);
        i2c->DR = buf[i];
        i2c->CR1 |= I2C_ACK;
        while ((i2c->SR1 & I2C_TxE) == 0) {
            // Wait for EV8
        }
    }

    // Stop Data;
    while ((i2c->SR1 & I2C_BTF) == 0) {
        // Wait for EV8_2
    }
    
    i2c_master_stop();

    return 0;
}

int i2c_master_read(uint8_t *buf, uint16_t len, uint8_t slave_addr)
{
    (void)buf;
    (void)len;
    (void)slave_addr;

    return 0;
}
