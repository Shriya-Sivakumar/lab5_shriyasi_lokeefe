#include <unistd.h>

#include <gpio.h>
#include <rcc.h>
#include <uart_polling.h>

/** @brief The UART register map. */
struct uart_reg_map {
    volatile uint32_t SR;   /**< Status Register */
    volatile uint32_t DR;   /**<  Data Register */
    volatile uint32_t BRR;  /**<  Baud Rate Register */
    volatile uint32_t CR1;  /**<  Control Register 1 */
    volatile uint32_t CR2;  /**<  Control Register 2 */
    volatile uint32_t CR3;  /**<  Control Register 3 */
    volatile uint32_t GTPR; /**<  Guard Time and Prescaler Register */
};

/** @brief Base address for UART2 */
#define UART2_BASE  (struct uart_reg_map *) 0x40004400

/** @brief Enable  Bit for UART Config register */
#define UART_EN (1 << 13)
#define TRANSMITTER_EN (1 << 3)
#define RECEIVER_EN (1 << 2)

/** @brief Enable bit ofr UART Clock register */
#define UART_CLOCK_EN (1 << 17)

#define UART_SR_TXE (1 << 7)
#define UART_SR_RXNE (1 << 5)

/**
 * @brief initializes UART to given baud rate with 8-bit word length, 1 stop bit, 0 parity bits
 *
 * @param baud Baud rate
 */
void uart_polling_init (int baud){
    
    struct uart_reg_map *uart = UART2_BASE;
    struct rcc_reg_map *rcc = RCC_BASE;
    
    gpio_init(GPIO_A, 2u, MODE_ALT, OUTPUT_PUSH_PULL,
    OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);
    gpio_init(GPIO_A, 3u, MODE_ALT, OUTPUT_OPEN_DRAIN,
    OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);

    rcc->apb1_enr |= UART_CLOCK_EN;
    
    uart->BRR = (16000000u + baud / 2u) / baud;
    
    uart->CR1 |= TRANSMITTER_EN;
    uart->CR1 |= RECEIVER_EN;
    uart->CR1 |= UART_EN;
    return;
}

/**
 * @brief transmits a byte over UART
 *
 * @param c character to be sent
 */
void uart_polling_put_byte (char c){
    (void) c;
    struct uart_reg_map *uart = UART2_BASE;
    while (((uart->SR)&UART_SR_TXE) == 0);
    uart->DR = c;
    return;
}

/**
 * @brief receives a byte over UART
 */
char uart_polling_get_byte () {
    struct uart_reg_map *uart = UART2_BASE;
    while (((uart->SR)&UART_SR_RXNE) == 0);
    char c = uart->DR;
    return c;
}
