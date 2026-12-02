/**
 * @file   syscall.c
 *
 * @brief  Kernel implementations of the newlib system calls: console I/O
 *         over interrupt-driven UART, heap management for malloc, exit,
 *         and stand-ins for the file calls newlib expects.
 *
 * @date   10/27/2026
 *
 * @author Lachlan O'Keefe
 */

#include <unistd.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <syscall.h>
#include <arm.h>
#include <printk.h>
#include <uart.h>
#include <lcd_driver.h>
#include <uart.h>

/** @brief Marks a parameter as intentionally unused */
#define UNUSED __attribute__((unused))

/** @brief Max chars for a 32-bit int as a string: sign + 10 digits + '\0' */
#define INT_STR_MAX_LEN (12)

/** @brief ASCII end-of-transmission: closes the input stream */
#define EOT_CHAR (4)

/** @brief ASCII delete: some terminals send this for backspace */
#define DEL_CHAR (0x7F)

/** @brief Moves the cursor back, overwrites with a space, moves back again */
#define ERASE_SEQ "\b \b"

/** @brief Start of the user heap, defined in the linker script */
extern char __heap_low[];

/** @brief End of the user heap, defined in the linker script */
extern char __heap_top[];

/** @brief Current program break; the heap starts out empty */
static char *heap_limit = __heap_low;

/**
 * @brief  Waits until a byte is available in the UART RX buffer.
 *
 * @return The received byte.
 */
static char get_byte_blocking(void)
{
  char c;

  while (uart_get_byte(&c) < 0)
  {
    // loopinggg until the RX interrupt delivers a byte
  }
  return c;
}

/**
 * @brief  Waits until there is room in the UART TX buffer, then queues a byte.
 *
 * @param  c  The byte to send.
 */
static void put_byte_blocking(char c)
{
  while (uart_put_byte(c) < 0)
  {
    // loopinggg until the TX interrupt drains some room
  }
}

/**
 * @brief  Queues a null-terminated string for UART transmission.
 *
 * @param  str  The string to send.
 */
static void put_str_blocking(const char *str)
{
  while (*str != '\0')
  {
    put_byte_blocking(*str++);
  }
}

/**
 * @brief  Converts a signed integer to a null-terminated decimal string.
 *
 * @param  value  The integer to convert.
 * @param  buf    Output buffer; must hold at least INT_STR_MAX_LEN chars.
 */
static void int_to_str(int value, char *buf)
{
  char tmp[INT_STR_MAX_LEN];
  int i = 0, j = 0;

  // Convert through unsigned so INT_MIN doesn't overflow
  unsigned int u = (value < 0) ? -(unsigned int)value : (unsigned int)value;

  do
  {
    tmp[i++] = '0' + (u % 10);
    u /= 10;
  } while (u > 0);

  if (value < 0)
  {
    buf[j++] = '-';
  }

  // Digits came out backwards, so reverse them
  while (i > 0)
  {
    buf[j++] = tmp[--i];
  }
  buf[j] = '\0';
}

/**
 * @brief  Moves the program break by incr bytes.
 *
 * @param  incr  Bytes to grow (positive) or shrink (negative) the heap.
 *
 * @return The previous program break, or (void *)-1 if the request
 *         would move the break outside the heap.
 */
void *sys_sbrk(int incr)
{
  if (heap_limit + incr <= __heap_top && heap_limit + incr >= __heap_low)
  {
    char *prev_limit = heap_limit;
    heap_limit += incr;
    return prev_limit;
  }

  return (void *)-1;
}

/**
 * @brief  Writes len bytes from ptr to stdout (UART).
 *
 * @param  file  File descriptor; only STDOUT_FILENO is supported.
 * @param  ptr   Buffer of bytes to write.
 * @param  len   Number of bytes to write.
 *
 * @return Number of bytes written, or -1 if file is not stdout.
 */
int sys_write(int file, char *ptr, int len)
{
  if (file != STDOUT_FILENO)
  {
    return -1;
  }

  for (int i = 0; i < len; i++)
  {
    put_byte_blocking(ptr[i]);
  }

  return len;
}

/**
 * @brief  Reads up to len bytes from stdin (UART), echoing as it goes.
 *
 *         Returns early on newline (included in the buffer) or EOT.
 *         Backspace removes the previous character. \\r, \\n, and \\r\\n
 *         are each treated as a single newline.
 *
 * @param  file  File descriptor; only STDIN_FILENO is supported.
 * @param  ptr   Buffer to read into.
 * @param  len   Maximum number of bytes to read.
 *
 * @return Number of bytes read, or -1 if file is not stdin.
 */
int sys_read(int file, char *ptr, int len)
{
  // Static so the \n of a \r\n pair can be skipped even if it
  // arrives at the start of the next read
  static bool last_was_cr = false;
  int count = 0;

  if (file != STDIN_FILENO)
  {
    return -1;
  }

  while (count < len)
  {
    char c = get_byte_blocking();

    // The \r already ended the line, so drop the \n that follows it
    if (c == '\n' && last_was_cr)
    {
      last_was_cr = false;
      continue;
    }
    last_was_cr = (c == '\r');

    switch (c)
    {
    case EOT_CHAR:
      return count;

    case '\b':
    case DEL_CHAR:
      // Nothing to erase at the start; don't eat the prompt
      if (count > 0)
      {
        count--;
        put_str_blocking(ERASE_SEQ);
      }
      break;

    case '\r':
    case '\n':
      ptr[count++] = '\n';
      put_byte_blocking('\n');
      return count;

    default:
      ptr[count++] = c;
      put_byte_blocking(c);
      break;
    }
  }

  return count;
}

/**
 * @brief  Exits the user program: prints and displays the exit code,
 *         flushes UART, then sleeps forever with interrupts disabled.
 *
 * @param  status  The user program's exit code.
 */
void sys_exit(int status)
{
  char buf[INT_STR_MAX_LEN];

  int_to_str(status, buf);

  printk("%s", buf);
  uart_flush();
  // lcd_print(buf);

  disable_interrupts();
  while (1)
  {
    wait_for_interrupt();
  }
}

/**
 * @brief  Closes a file. There is no filesystem, so this always fails.
 *
 * @param  file  File descriptor (unused).
 *
 * @return -1, always.
 */
int sys_close(UNUSED int file)
{
  return -1;
}

/**
 * @brief  Gets file status. Every file is reported as a character device
 *         (the console), which makes newlib line-buffer stdout.
 *
 * @param  file  File descriptor (unused).
 * @param  st    Status struct to fill in.
 *
 * @return 0, always.
 */
int sys_fstat(UNUSED int file, struct stat *st)
{
  st->st_mode = S_IFCHR;
  return 0;
}

/**
 * @brief  Reports whether a file is a terminal. stdin and stdout are the
 *         serial console, so this always says yes.
 *
 * @param  file  File descriptor (unused).
 *
 * @return 1, always.
 */
int sys_isatty(UNUSED int file)
{
  return 1;
}

/**
 * @brief  Repositions a file offset. The console can't seek, so this
 *         does nothing.
 *
 * @param  file  File descriptor (unused).
 * @param  ptr   Offset (unused).
 * @param  dir   Whence (unused).
 *
 * @return 0, always.
 */
int sys_lseek(UNUSED int file, UNUSED int ptr, UNUSED int dir)
{
  return 0;
}