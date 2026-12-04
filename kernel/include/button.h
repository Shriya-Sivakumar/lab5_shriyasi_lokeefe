#include <unistd.h>

typedef enum button {
    BUTTON1 = 0,
    BUTTON2 = 1
} button_t;

typedef struct button_func {
    void(*button_callback)(void);
} button_func_t;



void buttons_init();

void button_stop(button_t button);

void sys_register_button_callback(button_t button, void (*callback)(void));

void button1_irq_handler();

void button2_irq_handler();

