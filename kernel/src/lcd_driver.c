/**
 * @file lcd_driver.c
 *
 * @brief LCD Driver
 *
 * @date
 * @author Shriya, Lachlan
 */

#include <unistd.h>

#include <i2c.h>
#include <lcd_driver.h>
#include <printk.h>

#include <systick.h>

#define INIT_BUF_SIZE 2
#define BUF_SIZE 4
#define RS (1 << 0)
#define E (1 << 2)
#define BL (1 << 3) // backlight
#define SLAVE_ADDR (0x4E >> 1) // Shift right by 1
#define DB7 (1 << 7)


static void write_to_lcd(uint8_t cmd) {
    uint8_t buf[BUF_SIZE];
    uint8_t upper;
    uint8_t lower;
    upper = (cmd & 0xF0);
    lower = (cmd << 4);
    buf[0] = (E | BL | upper);
    buf[1] = (BL | upper);
    buf[2] = (E | BL | lower);
    buf[3] = (BL | lower);
    i2c_master_write(buf, BUF_SIZE, SLAVE_ADDR);
    systick_delay(1);
}

void sys_lcd_driver_init() {
    // Initialize i2c with 100kHz clock
    uint16_t clk = 100; //100 kHz (I realized this was being shortened to u16 
                        //anyways because the paramtere is only 16 bit in i2c_master_init)
    i2c_master_init(clk); 

    uint8_t slave_addr = SLAVE_ADDR;

    // Initialize buffer
    uint16_t len = INIT_BUF_SIZE;
    uint8_t buf[INIT_BUF_SIZE];

    systick_delay(4);

    // Place initialization instruction in buffer
    uint8_t init = 0x30;

    buf[0] = (E | BL | init);
    buf[1] = (BL | init);

    
    i2c_master_write(buf, len, slave_addr);
    systick_delay(5);

    i2c_master_write(buf, len, slave_addr);
    systick_delay(1);
    i2c_master_write(buf, len, slave_addr);
    systick_delay(1);

    // 4rth instruction
    init = 0x20;
    buf[0] = (E | BL | init);
    buf[1] = (BL | init);
    i2c_master_write(buf, len, slave_addr);
    systick_delay(1);

    // added these in lab 5
    write_to_lcd(0x28);
    write_to_lcd(0x0C);
    write_to_lcd(0x06);
    // end additions

    sys_lcd_clear();

    return;
}

void sys_lcd_print(char *input){

    uint8_t slave_addr = SLAVE_ADDR;
    uint16_t len = BUF_SIZE;
    uint8_t buf[BUF_SIZE];
    
    uint8_t upper;
    uint8_t lower;

    int i = 0;
    char c = input[i];
    while (c != '\0') {
        upper = (c & 0xF0);
        lower = (c << 4);

        // printk("upper lower: %x %x\n", upper, lower);

        buf[0] = (RS | E | BL | upper);
        buf[1] = (RS | BL | upper);
        buf[2] = (RS | E | BL | lower);
        buf[3] = (RS | BL | lower);

        // printk("buf0 %x, buf1 %x, buf2 %x, buf3 %x\n", buf[0], buf[1], buf[2], buf[3]);

        i2c_master_write(buf, len, slave_addr);
        systick_delay(1);
        i++;
        c = input[i];
    }

    return;
}

void sys_lcd_set_cursor(uint8_t row, uint8_t col){
    uint8_t display_position = col << 4;
    uint8_t DDRAM_offset = 0x40*row;

    uint8_t slave_addr = SLAVE_ADDR;
    uint16_t len = BUF_SIZE;
    uint8_t buf[BUF_SIZE];

    buf[0] = (E | BL | DB7 | DDRAM_offset);
    buf[1] = (BL | DB7 | DDRAM_offset);
    buf[2] = (E | BL | display_position);
    buf[3] = (BL | display_position);

    i2c_master_write(buf, len, slave_addr);
    systick_delay(1);

    return;
}

void sys_lcd_clear() {
    uint8_t slave_addr = SLAVE_ADDR;
    uint16_t len = BUF_SIZE;
    uint8_t buf[BUF_SIZE];

    uint8_t upper = 0;
    uint8_t lower = (1<<4);

    buf[0] = (E | BL | upper);
    buf[1] = (BL | upper);
    buf[2] = (E | BL | lower);
    buf[3] = (BL | lower);

    i2c_master_write(buf, len, slave_addr);
    systick_delay(1);// wait for clear to take effect
    return;
}
