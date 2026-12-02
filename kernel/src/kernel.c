#include <stdlib.h>
#include <string.h>

#include <gpio.h>

#include <systick.h>
#include <lcd_driver.h>
#include <keypad_driver.h>


#include <timer.h>
#include <nvic.h>

#include "arm.h"
#include "kernel.h"
#include "timer.h"
#include "i2c.h"
#include "lcd_driver.h"
#include "printk.h"
#include "uart_polling.h"
#include "uart.h"
#include "stdint.h"
#include "syscall.h"
#include "stdio.h"
#include "unistd.h"
#include "string.h"
#include "arm.h"


#define BAUD_RATE_115200 115200

int kernel_main() {
  //Do not remove this function
    init_349();

    // timer_init(2, 16, 100);
    // gpio_init(GPIO_A, 8u, MODE_GP_OUTPUT, OUTPUT_PUSH_PULL,
    //           OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);
    // gpio_init(GPIO_B, 10u, MODE_GP_OUTPUT, OUTPUT_PUSH_PULL,
    //           OUTPUT_SPEED_LOW, PUPD_NONE, ALT7);
    uart_init(BAUD_RATE_115200);
    // i2c_master_init();
    enter_user_mode();  

    while(1){
    }
    

    return 0;
}
