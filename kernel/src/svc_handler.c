/**
 * @file   svc_handler.c
 *
 * @brief  C portion of the SVC handler: decodes the SVC number from the
 *         user's svc instruction and dispatches to the matching syscall.
 *
 * @date   10/27/2026
 *
 * @author Lachlan O'Keefe
 */

#include <stdint.h>
#include <debug.h>
#include <svc_num.h>
#include <syscall.h>
#include <syscall_thread.h>
#include <syscall_mutex.h>
#include <servok.h>
#include <printk.h>
#include <motor_driver.h>
#include <button.h>
#include <lcd_driver.h>

/** @brief Index of saved pc */
#define FRAME_PC (6)

/** @brief Index of saved xPSR */
#define FRAME_XPSR (7)

/** @brief Number of words the hardware stacks on exception entry */
#define FRAME_WORDS (8)

/** @brief set when hardware added a padding word below
 * the frame to keep the stack 8-byte aligned, needed
 * in the case where we have 5+ arguments to know where
 * they are */
#define XPSR_STACK_PADDED (1U << 9)

/** @brief Size in bytes of a 16-bit Thumb svc instruction */
#define SVC_INSTR_SIZE (2)

/** @brief Mask for the 8-bit immediate in a Thumb svc instruction */
#define SVC_IMM_MASK (0xFF)

/**
 * @brief  Gets a syscall's 5th argument, which the caller passed on its stack
 *
 * @param  frame  The user's exception stack frame on the PSP.
 *
 * @return The 5th argument
 */
static uint32_t get_arg4(uint32_t *frame)
{
  uint32_t *above = &frame[FRAME_WORDS];
  if (frame[FRAME_XPSR] & XPSR_STACK_PADDED)
    above++;
  return above[0];
}

/**
 * @brief  Dispatches a system call made by a user program via svc.
 *
 * @param  frame  The user's exception stack frame on the PSP. The syscall's
 *                return value is written into the saved r0, since hardware
 *                restores r0 from here on exception return.
 */
void svc_c_handler(uint32_t *frame)
{
  // The saved pc points just past the 2-byte svc; its low byte is the number
  uint16_t *svc_instr = (uint16_t *)(frame[FRAME_PC] - SVC_INSTR_SIZE);
  int svc_number = *svc_instr & SVC_IMM_MASK;

  uint32_t arg0 = frame[0];
  uint32_t arg1 = frame[1];
  uint32_t arg2 = frame[2];
  uint32_t arg3 = frame[3];

  switch (svc_number)
  {
  case SVC_SBRK:
    frame[0] = (uint32_t)sys_sbrk((int)arg0);
    break;
  case SVC_WRITE:
    frame[0] = sys_write((int)arg0, (char *)arg1, (int)arg2);
    break;
  case SVC_CLOSE:
    frame[0] = sys_close((int)arg0);
    break;
  case SVC_FSTAT:
    frame[0] = sys_fstat((int)arg0, (void *)arg1);
    break;
  case SVC_ISATTY:
    frame[0] = sys_isatty((int)arg0);
    break;
  case SVC_LSEEK:
    frame[0] = sys_lseek((int)arg0, (int)arg1, (int)arg2);
    break;
  case SVC_READ:
    frame[0] = sys_read((int)arg0, (char *)arg1, (int)arg2);
    break;
  case SVC_EXIT:
    sys_exit((int)arg0);
    break;

  case SVC_THR_INIT:
    frame[0] = sys_thread_init(arg0, arg1, (void *)arg2, arg3);
    break;
  case SVC_THR_CREATE:
    frame[0] = sys_thread_create((void *)arg0, arg1, arg2, arg3,
                                 (void *)get_arg4(frame));
    break;
  case SVC_THR_KILL:
    sys_thread_kill();
    break;
  case SVC_SCHD_START:
    frame[0] = sys_scheduler_start(arg0);
    break;
  case SVC_WAIT:
    sys_wait_until_next_period();
    break;
  case SVC_TIME:
    frame[0] = sys_get_time();
    break;
  case SVC_PRIORITY:
    frame[0] = sys_get_priority();
    break;
  case SVC_THR_TIME:
    frame[0] = sys_thread_time();
    break;

  //mutex stuff for later
  case SVC_MUT_INIT:
    frame[0] = (uint32_t)sys_mutex_init(arg0);
    break;
  case SVC_MUT_LOK:
    sys_mutex_lock((kmutex_t *)arg0);
    break;
  case SVC_MUT_ULK:
    sys_mutex_unlock((kmutex_t *)arg0);
    break;

  case SVC_SERVO_ENABLE:
    frame[0] = sys_servo_enable((uint8_t)arg0, (uint8_t)arg1);
    break;
  case SVC_SERVO_SET:
    frame[0] = sys_servo_set((uint8_t)arg0, (uint8_t)arg1);
    break;

  /** TODO: Add cases for set_motor and reg_enc_callback */

  case SVC_SET_MOTOR:
    frame[0] = sys_motor_set((enum motor_mapping)arg0, (uint32_t)arg1, (direction_t)arg2);
    break;

  case SVC_REG_ENC_CALLBACK:
    frame[0] = sys_register_encoder_callback((uint32_t)arg0, (void *)arg1);
    break;
  
  case SVC_REG_BUT_CALLBACK:
    frame[0] = 0;
    sys_register_button_callback((uint32_t)arg0, (void*)arg1);
    break;

  case SVC_LCD_PRINT:
    frame[0] = 0;
    sys_lcd_print((char *)arg0);
    break;
  
  case SVC_LCD_SET_CURSOR:
    frame[0] = 0;
    sys_lcd_set_cursor((uint8_t)arg0, (uint8_t)arg1);
    break;

  case SVC_LCD_CLEAR:
    frame[0] = 0;
    sys_lcd_clear();
    break;
  
  case SVC_LCD_DRIVER_INIT:
    frame[0] = 0;
    sys_lcd_driver_init();
    break;
    
  default:
    DEBUG_PRINT("Not implemented, svc num %d\n", svc_number);
    ASSERT(0);
  }
}