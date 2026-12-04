#ifndef _LCD_DRIVER_H_
#define _LCD_DRIVER_H_

#include <unistd.h>

void sys_lcd_driver_init();
void sys_lcd_print(char *input);
void sys_lcd_set_cursor(uint8_t row, uint8_t col);
void sys_lcd_clear();

#endif /* _LCD_DRIVER_H_ */