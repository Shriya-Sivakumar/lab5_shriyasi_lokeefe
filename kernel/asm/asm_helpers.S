.cpu cortex-m4
.syntax unified
.thumb

.section .text

.thumb_func
.global enter_user_mode
enter_user_mode:
  ldr   r0, =__psp_stack_top   @ load PSP
  msr   psp, r0
  b     _crt0                   @branch to crt0 command

  .ltorg
  bkpt
  