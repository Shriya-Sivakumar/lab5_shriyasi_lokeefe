/**
 * @file uart.c
 *
 * @brief Functions to initialize UART, read, write, and flush buffer 
 *
 * @date       
 *
 * @author Shriya
 */

#include <unistd.h>
#include <rcc.h>
#include <uart.h>
#include <uart_polling.h>
#include <nvic.h>

//for interrupt stuff
#include <arm.h>
#include <gpio.h>

static void fifo_init(void);
static void rx_write(uint8_t data);
static void tx_write(uint8_t data);
static uint8_t rx_read(void);
static uint8_t tx_read(void);
static uint8_t rx_is_full(void);
static uint8_t rx_is_empty(void);
static uint8_t tx_is_full(void);
static uint8_t tx_is_empty(void);
static void uart_rx_irq_handler(void);
static void uart_tx_irq_handler(void);

#define UNUSED __attribute__((unused))

/** @brief UART register map */
struct uart_reg_map {
    volatile uint32_t SR;   /**< Status Register */
    volatile uint32_t DR;   /**<  Data Register */
    volatile uint32_t BRR;  /**<  Baud Rate Register */
    volatile uint32_t CR1;  /**<  Control Register 1 */
    volatile uint32_t CR2;  /**<  Control Register 2 */
    volatile uint32_t CR3;  /**<  Control Register 3 */
    volatile uint32_t GTPR; /**<  Guard Time and Prescaler Register */
};

#define BUF_SIZE 256 //Arbitrary, change if needed

struct fifo {
    volatile uint8_t empty;
    volatile uint8_t full;
    volatile uint32_t count;
    volatile uint32_t rd_ptr;
    volatile uint32_t wr_ptr;
    volatile uint32_t size;
    volatile uint8_t *q;
};

static volatile uint8_t rx_buf[BUF_SIZE];
static volatile uint8_t tx_buf[BUF_SIZE];
static struct fifo rx_fifo;
static struct fifo tx_fifo;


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

/** @brief Enable bits for interrupts in CR1*/
#define UART_RXNEIE (1 << 5)
#define UART_TXEIE (1 << 7)

void uart_init(int baud){
    struct uart_reg_map *uart = UART2_BASE;
    struct rcc_reg_map *rcc = RCC_BASE;

    gpio_init(GPIO_A, 2u, MODE_ALT, OUTPUT_PUSH_PULL,
              OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);
    gpio_init(GPIO_A, 3u, MODE_ALT, OUTPUT_OPEN_DRAIN,
              OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);

    rcc->apb1_enr |= UART_CLOCK_EN;

    uart->BRR = (16000000u + baud / 2u) / baud;
    
    // I'm not sure if I need these three but I did it just in case
    uart->CR1 |= TRANSMITTER_EN;
    uart->CR1 |= RECEIVER_EN;
    uart->CR1 |= UART_EN;

    // Enable UART interrupt in NVIC, IRQ number 38
    nvic_irq(38, IRQ_ENABLE);

    // Initialize rx and tx fifos
    fifo_init();

    // Enable RX interrupt because rx fifo is not full,
    // so software is able to recieve stuff from hardware.
    // Don't want to enable TX interrupt because tx fifo is
    // empty so there is nothing to transmit.
    uart->CR1 |= UART_RXNEIE;
    uart->CR1 &= ~UART_TXEIE;

}

/** @brief If TX buffer is not full, write to buffer
 * otherwise return -1. If write was successful,
 * then TX buffer is no longer empty, so enable 
 * TX interrupts to read data from buffer
 */
int uart_put_byte(char c){
    struct uart_reg_map *uart = UART2_BASE;
    disable_interrupts();
    if (tx_is_full()) {
        enable_interrupts();
        return -1;
    } else {
        tx_write((uint8_t)c);
        //if TX buffer is not empty, enable tx interrupts
        if (!tx_is_empty()){
            uart->CR1 |= UART_TXEIE;
        }
        enable_interrupts();
        return 0;
    }
}// just added the enable/disable interrupts wrapper

/** @brief If RX buffer is not empty, read from 
 * buffer, otherwise return -1. If read was successful,
 * RX buffer is no longer full (if it was before), so
 * allow RX interrupts to write more data to buffer
 */
int uart_get_byte(char *c){
    struct uart_reg_map *uart = UART2_BASE;
    disable_interrupts();
    if (rx_is_empty()) {
        enable_interrupts();
        return -1;
    } else {
        uint8_t data = rx_read();
        *c = (char)data;
        // Since RX buffer is no longer full,
        // allow RX interrupts
        if (!rx_is_full()) {
            uart->CR1 |= UART_RXNEIE;
        }
        enable_interrupts();
        return 0;
    }
}


/** @brief Call rx handler if RXNE is set, 
 * call tx handler if TXE is set in status register, 
 * then clear interrupt pending bit
 */
void uart_irq_handler(){
    struct uart_reg_map *uart = UART2_BASE;
    // May call both handlers if both bits are set
    if ((uart->SR & UART_SR_RXNE) && (uart->CR1 & UART_RXNEIE)) {
        uart_rx_irq_handler();
    }
    if ((uart->SR & UART_SR_TXE) && (uart->CR1 & UART_TXEIE)) {
        uart_tx_irq_handler();
    }

    // Clear interrupt pending bit
    nvic_clear_pending(38);
}

/** @brief Handler for RX interrupt
 * reads data from RX data register and
 * enqueues into RX buffer. If RX buffer is
 * full, don't allow RX interrupts
 */
void uart_rx_irq_handler(){
    //assert(rx_fifo.full != 1);
    struct uart_reg_map *uart = UART2_BASE;
    uint8_t data = uart->DR;
    rx_write(data);
    if (rx_is_full()) {
      uart->CR1 &= ~UART_RXNEIE;
    }
}

/** @brief Handler for TX interrupt
 * dequeues an element from TX buffer and
 * writes it to TX data register
 */
void uart_tx_irq_handler(){
    //assert(tx_fifo.empty != 1);
    struct uart_reg_map *uart = UART2_BASE;
    uint8_t data = tx_read();
    uart->DR = data;
    // If read emptied TX buffer, disable TX interrupts
    // because there is nothing to transmit
    if (tx_is_empty()) {
        uart->CR1 &= ~UART_TXEIE;
    }
}


/** @brief Uses polling to drain TX buffer 
 * then reinitializes both fifos and resets
 * interrupt enable bits to allow RX interrupts
 * but not TX interrupts
*/
void uart_flush(void) {
    struct uart_reg_map *uart = UART2_BASE;
    //disallow TX
    uart->CR1 &= ~UART_TXEIE;
    while (!tx_is_empty()) {
        while (!(uart->SR & UART_SR_TXE));
        uart->DR = tx_read();
    }
    fifo_init();
    //allow RX
    uart->CR1 |= UART_RXNEIE;
}


// Helper functions for RX and TX fifos
void fifo_init() {
    rx_fifo.empty = 1;
    rx_fifo.full = 0;
    rx_fifo.count = 0;
    rx_fifo.rd_ptr = 0;
    rx_fifo.wr_ptr = 0;
    rx_fifo.size = BUF_SIZE;
    rx_fifo.q = rx_buf;

    tx_fifo.empty = 1;
    tx_fifo.full = 0;
    tx_fifo.count = 0;
    tx_fifo.rd_ptr = 0;
    tx_fifo.wr_ptr = 0;
    tx_fifo.size = BUF_SIZE;
    tx_fifo.q = tx_buf;
}

void rx_write(uint8_t data) {
    //assert(rx_fifo.full != 1);

    rx_fifo.q[rx_fifo.wr_ptr] = data;
    rx_fifo.wr_ptr += 1;
    if (rx_fifo.wr_ptr == rx_fifo.size) {
      rx_fifo.wr_ptr = 0;
    }
    rx_fifo.count += 1;

    if (rx_fifo.count == rx_fifo.size) {
      rx_fifo.full = 1;
    }

    rx_fifo.empty = 0;
}

void tx_write(uint8_t data) {
    //assert(tx_fifo.full != 1);

    tx_fifo.q[tx_fifo.wr_ptr] = data;
    tx_fifo.wr_ptr += 1;
    if (tx_fifo.wr_ptr == tx_fifo.size) {
      tx_fifo.wr_ptr = 0;
    }
    tx_fifo.count += 1;

    if (tx_fifo.count == tx_fifo.size) {
      tx_fifo.full = 1;
    }

    tx_fifo.empty = 0;
}

uint8_t rx_read() {
    //assert(rx_fifo.empty != 1);

    uint8_t data = rx_fifo.q[rx_fifo.rd_ptr];
    rx_fifo.rd_ptr += 1;
    if (rx_fifo.rd_ptr == rx_fifo.size) {
      rx_fifo.rd_ptr = 0;
    }
    rx_fifo.count -= 1;

    if (rx_fifo.count == 0) {
      rx_fifo.empty = 1;
    }
    if (rx_fifo.count != rx_fifo.size) {
      rx_fifo.full = 0;
    }

    return data;
}

uint8_t tx_read() {
    //assert(tx_fifo.empty != 1);

    uint8_t data = tx_fifo.q[tx_fifo.rd_ptr];
    tx_fifo.rd_ptr += 1;
    if (tx_fifo.rd_ptr == tx_fifo.size) {
      tx_fifo.rd_ptr = 0;
    }
    tx_fifo.count -= 1;

    if (tx_fifo.count == 0) {
      tx_fifo.empty = 1;
    }
    if (tx_fifo.count != tx_fifo.size) {
      tx_fifo.full = 0;
    }

    return data;
}

uint8_t rx_is_full() {
    return rx_fifo.full;
}

uint8_t rx_is_empty() {
    return rx_fifo.empty;
}

uint8_t tx_is_full() {
    return tx_fifo.full;
}

uint8_t tx_is_empty() {
    return tx_fifo.empty;
}