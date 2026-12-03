/**
 * @file
 *
 * @brief
 *
 * @date
 *
 * @author
 */

#ifndef _SYSCALLS_H_
#define _SYSCALLS_H_

#include <sys/stat.h>
#include <stdint.h>

void *sys_sbrk(int incr);

int sys_write(int file, char *ptr, int len);

int sys_read(int file, char *ptr, int len);

void sys_exit(int status);

int sys_servo_enable(uint8_t channel, uint8_t enabled);

int sys_servo_set(uint8_t channel, uint8_t angle);

int sys_close(int file);
int sys_fstat(int file, struct stat *st);
int sys_isatty(int file);
int sys_lseek(int file, int ptr, int dir);

#endif /* _SYSCALLS_H_ */
