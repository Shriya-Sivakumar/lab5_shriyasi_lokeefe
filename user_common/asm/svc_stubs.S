/**
 * @file   swi_stubs.S
 *
 * @brief  Stub functions for newlib and 349libc syscalls
 *
 * @date
 * @author Shriya, Lachlan
 */

.cpu cortex-m4
.syntax unified
.section .swi_stub
.thumb

#include "../../kernel/include/svc_num.h"

.global _sbrk
_sbrk:
  svc SVC_SBRK          @ ask the kernel to move the program break
  bx  lr                @ return the previous break (in r0) to malloc

.global _write
_write:
  svc SVC_WRITE         @ ask the kernel to send bytes over UART
  bx  lr                @ return the number of bytes written

.global _close
_close:
  svc SVC_CLOSE         @ no filesystem kernel returns an error
  bx  lr

.global _fstat
_fstat:
  svc SVC_FSTAT         @ kernel reports the console as a character device
  bx  lr

.global _isatty
_isatty:
  svc SVC_ISATTY        @ kernel reports stdin/stdout as a terminal
  bx  lr

.global _lseek
_lseek:
  svc SVC_LSEEK         @ console cant seek so kernel returns 0
  bx  lr

.global _read
_read:
  svc SVC_READ          @ ask the kernel to read bytes from UART
  bx  lr                @ return the number of bytes read

.global _exit
_exit:
  svc SVC_EXIT          @ kernel prints the status and sleeps


/* syscalls, svc traps into the kernel, and the kernel puts the return
 * value in the stacked r0, which is r0 here after the svc.
 */

.type thread_init, %function
.global thread_init
thread_init:
  svc SVC_THR_INIT      @ sys_thread_init(max_threads, stack_size, idle_fn, max_mutexes)
  bx  lr

.type thread_create, %function
.global thread_create
thread_create:
  svc SVC_THR_CREATE    @ sys_thread_create(fn, prio, C, T, vargp)
  bx  lr

.type thread_kill, %function
.global thread_kill
thread_kill:
  svc SVC_THR_KILL      @ sys_thread_kill(), does not return
  bx  lr

.type scheduler_start, %function
.global scheduler_start
scheduler_start:
  svc SVC_SCHD_START    @ sys_scheduler_start(frequency)
  bx  lr

.type mutex_init, %function
.global mutex_init
mutex_init:
  svc SVC_MUT_INIT      @ sys_mutex_init(max_prio)
  bx  lr

.type mutex_lock, %function
.global mutex_lock
mutex_lock:
  svc SVC_MUT_LOK       @ sys_mutex_lock(mutex)
  bx  lr

.type mutex_unlock, %function
.global mutex_unlock
mutex_unlock:
  svc SVC_MUT_ULK       @ sys_mutex_unlock(mutex)
  bx  lr

.type wait_until_next_period, %function
.global wait_until_next_period
wait_until_next_period:
  svc SVC_WAIT          @ sys_wait_until_next_period()
  bx  lr

.type get_time, %function 
.global get_time
get_time:
  svc SVC_TIME          @ sys_get_time()
  bx  lr

.type get_priority, %function
.global get_priority
get_priority:
  svc SVC_PRIORITY      @ sys_get_priority()
  bx  lr

.type thread_time, %function
.global thread_time
thread_time:
  svc SVC_THR_TIME      @ sys_thread_time()
  bx  lr

.global servo_enable
servo_enable:
  svc SVC_SERVO_ENABLE  @ ask the kernel to enable/disable a servo channel
  bx  lr                @ 0 on success, -1 on failure

.global servo_set
servo_set:
  svc SVC_SERVO_SET     @ ask the kernel to set a servo angle
  bx  lr                @ 0 on success, -1 on failure

.global register_encoder_callback
register_encoder_callback:
  svc SVC_REG_ENC_CALLBACK
  bx lr

.global motor_set
motor_set:
  svc SVC_SET_MOTOR
  bx  lr

.global register_button_callback
register_button_callback:
  svc SVC_REG_BUT_CALLBACK
  bx lr

.global lcd_print
lcd_print:
  svc SVC_LCD_PRINT
  bx lr

.global lcd_set_cursor
lcd_set_cursor:
  svc SVC_LCD_SET_CURSOR
  bx lr

.global lcd_clear
lcd_clear:
  svc SVC_LCD_CLEAR
  bx lr

.global lcd_driver_init
lcd_driver_init:
  svc SVC_LCD_DRIVER_INIT
  bx lr

/* The following stubs are not required to be implemented */

.global _start
_start:
  bkpt

.global _kill
_kill:
  bkpt
  
.global _gettimeofday
_gettimeofday:
  bkpt

.global _times
_times:
  bkpt

.global _getpid
_getpid:
  bkpt

.thumb_func
.global idle_default
idle_default:
  wfi
  b idle_default
 
 
 