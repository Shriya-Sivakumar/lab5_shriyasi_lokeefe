/** @file   syscall_thread.c
 *
 *  @brief
 *
 *  @date
 *
 *  @author
 */

#include <stdint.h>
#include "syscall_thread.h"
#include "syscall_mutex.h"
#include <arm.h>
#include <systick.h>
#include <assert.h>
#include <syscall.h>
#include <mpu.h>
#include <debug.h>
#include <stdio.h>

/** @brief      Initial XPSR value, all 0s except thumb bit. */
#define XPSR_INIT 0x1000000

/** @brief Interrupt return code to user mode using PSP.*/
#define LR_RETURN_TO_USER_PSP 0xFFFFFFFD
/** @brief Interrupt return code to kernel mode using MSP.*/
#define LR_RETURN_TO_KERNEL_MSP 0xFFFFFFF1

/** @brief word size is 4 bytes */
#define WORD_SIZE 4

/** @brief System only supports maximum of 16 threads */
#define MAX_THREADS 16

/** @brief System only supports maximum of 32 mutexes */
#define MAX_MUTEXES 32

/** @brief Total stack space for thread in bytes*/
#define MAX_TOTAL_THREAD_STACK 32000

#define UINT_MAX8 0xFF
#define UINT_MAX32 0xFFFFFFFF

/**
 * @brief      Heap high and low pointers.
 */
//@{
extern char
    __thread_u_stacks_low,
    __thread_u_stacks_top,
    __thread_k_stacks_low,
    __thread_k_stacks_top;
//@}

// This may not work :(
extern void thread_kill();

/**
 * @brief      Precalculated values for UB test.
 */
float ub_table[] = {
    0.000, 1.000, .8284, .7798, .7568,
    .7435, .7348, .7286, .7241, .7205,
    .7177, .7155, .7136, .7119, .7106,
    .7094, .7083, .7075, .7066, .7059,
    .7052, .7047, .7042, .7037, .7033,
    .7028, .7025, .7021, .7018, .7015,
    .7012, .7009};

/**
 * @struct user_stack_frame
 *
 * @brief  Stack frame upon exception.
 */
typedef struct
{
  uint32_t r0;   /** @brief Register value for r0 */
  uint32_t r1;   /** @brief Register value for r1 */
  uint32_t r2;   /** @brief Register value for r2 */
  uint32_t r3;   /** @brief Register value for r3 */
  uint32_t r12;  /** @brief Register value for r12 */
  uint32_t lr;   /** @brief Register value for lr*/
  uint32_t pc;   /** @brief Register value for pc */
  uint32_t xPSR; /** @brief Register value for xPSR */
} interrupt_stack_frame;

/** @brief stack frame to mimic a saved stack while
 * context switching. This is stored in the thread's
 * kernel stack during thread_create, with the thread's
 * frame pointer pointing to it. That way, when PendSV's
 * context switches to the thread for the first time
 * it will appear as though the thread had been running
 * and then was switched out, and PendSV's asm handler
 * will place the appropriate values in the PSP and lr
 * registers.
 *
 * the lr register here holds exc_return because this
 * struct is placed in MSP (thread's kernel stack). When
 * it starts, this frame is popped from the kernel stack
 * which sees the exc_return code set to thread mode with
 * psp. It then pops the interrupt stack frame from PSP
 * (thread's user stack) which will start off with
 * thread_kill in its lr register.
 *
 * The registers r4 through r11 simply serve as place holders
 * so the correct data ends up in the correct register for
 * exc_return and psp when pendSV is run
 */
typedef struct
{
  uint32_t r4;         /** @brief Register value for r4 */
  uint32_t r5;         /** @brief Register value for r5 */
  uint32_t r6;         /** @brief Register value for r6 */
  uint32_t r7;         /** @brief Register value for r7 */
  uint32_t r8;         /** @brief Register value for r8 */
  uint32_t r9;         /** @brief Register value for r9 */
  uint32_t r10;        /** @brief Register value for r10 */
  uint32_t r11;        /** @brief Register value for r11 */
  uint32_t psp;        /** @brief Register value for psp */
  uint32_t exc_return; /** @brief Register value for link register (lr) */
} thread_stack_t;


/** @brief Global Kernel State */
/** @brief TCB that is currently RUNNING on CPU */
static tcb_t *current_tcb;

/** @brief TCB that was previously RUNNING
 * used for context switching in pendSV
 */
static tcb_t *prev_tcb;

/** @brief Linked list holding all tcbs
 * with WAITING schedulability status
 */
static tcb_t *waiting_tcbs;

/** @brief Linked list holding all tcbs
 * with RUNNABLE schedulability status
 */
static tcb_t *runnable_tcbs;

/** @brief Idle TCB to run idle
 * function when there is nothing else to do
 */
static tcb_t *idle_tcb;

/** @brief Default thread TCB that initializes all
 * other threads. This thread will always be WAITING,
 * it must never be scheduled by the kernel. It will start
 * running if the idle thread kills itself and there are no
 * threads waiting or runnable.
 */
static tcb_t *default_tcb;

/** @brief Number of active threads */
static uint8_t num_tcbs;

/** @brief Global kernel time */
uint32_t global_ticks;

/** @brief Max threads defined by user
 * in thread_init
 */
static uint8_t user_max_threads;

/** @brief Size of each thread stack */
static uint32_t thread_stack_size;

/** @brief Array holding all TCBs */
static tcb_t tcb_array[MAX_THREADS];

/** @brief Max mutexes defined by user in 
 * thread_init
 */
static uint32_t user_max_mutexes;

/** @brief Array holding all mutexes */
static kmutex_t mutex_array[MAX_MUTEXES];

/** @brief bit vector tracking used entries in 
 * mutex_array
 */
static uint32_t mutex_vec;



/** @brief This function will implement RMS scheduling
 * It is called by the systick handler to figure out which thread
 * to schedule next. This function checks if there is only the
 * idle thread or if there are no threads and returns the default
 * thread in either case.
 *
 * Automatically removes the tcb from the runnable_tcbs list.
 * If this tcb is not used, the caller is responsible for calling
 * add_to_runnable to add the tcb back to the list.
 *
 * This function will never return NULL
 *
 */
static tcb_t *find_next_thread_to_run(uint8_t current_bad)
{
  // If only idle and default TCBs exist
  // return default tcb
  if (num_tcbs == 2)
    return default_tcb;


  // If there are no runnable TCBs, return idle tcb
  // This can only happen if the current thread is the
  // idle thread
  if (runnable_tcbs == NULL) {
    return idle_tcb;
  }


  //Find highest priority thread in runnable TCBs
  tcb_t *best = NULL;  

  if(!current_bad && current_tcb->is_active && !current_tcb->blocked && !(current_tcb == default_tcb)){
    best = current_tcb;
  } else {
    best = runnable_tcbs;
  }


  tcb_t *best_prev = NULL;
  
  if (best->blocked | (runnable_tcbs->priority < best->priority && !runnable_tcbs->blocked)) {
      best = runnable_tcbs;
  }

 
  tcb_t *prev = runnable_tcbs;
  for (tcb_t *curr = runnable_tcbs->next; curr != NULL; curr = curr->next) {
    if (best->blocked | (curr->priority < best->priority && !curr->blocked)) {
      best = curr;
      best_prev = prev;
    }
    prev = curr;
  }



  // Remove from runnable TCBs
  if(best == runnable_tcbs || best != current_tcb){
    if (best_prev == NULL)
      runnable_tcbs = best->next;
    else {
      ASSERT(best_prev != best->next);
      best_prev->next = best->next;
    }
    best->next = NULL;
  }

  return best;
}


/** @brief Add tcb to runnable tcbs list.
 * Always adds to the top of the list. Input
 * tcb must not be NULL and must have RUNNABLE
 * status.
 */
static void add_to_runnable(tcb_t *tcb)
{
  ASSERT(tcb != NULL);
  ASSERT(tcb->status == RUNNABLE);
  if (runnable_tcbs == NULL)
  {
    runnable_tcbs = tcb;
    tcb->next = NULL;
  }
  else
  {
    tcb_t *top = runnable_tcbs;
    runnable_tcbs = tcb;
    tcb->next = top;
    ASSERT(tcb->next != tcb);
  }
}

/** @brief Add tcb to waiting tcbs list.
 * Always adds to the top of the list. Input
 * tcb must not be NULL and must have WAITING
 * status.
 */
static void add_to_waiting(tcb_t *tcb)
{
  assert(tcb != NULL);
  assert(tcb->status == WAITING);
  if (waiting_tcbs == NULL)
  {
    waiting_tcbs = tcb;
    tcb->next = NULL;
  }
  else
  {
    tcb_t *top = waiting_tcbs;
    waiting_tcbs = tcb;
    tcb->next = top;
  }
}

/** @brief C handler for PendSV
 * Saves the context pointer, which holds the MSP
 * for the thread being switched out, to the frame entry
 * of the thread's TCB. It then checks SVC status and
 * sets the previous thread's status to kernel mode if
 * necessary. Then it checks if the thread being switched
 * in was in kernel mode when interrupted. If so, it calls
 * set_svc_status(1) to tell the processor that an SVC
 * was being handled. Finally, it grabs the MSP pointer
 * saved in the current thread's TCB and returns that
 * value.
 *
 * For our implementation, we assume the scheduler was
 * run before calling pend_pendSV, so the previous thread
 * being switched out is already stored in prev_tcb and
 * the next thread being switched in is stored in current_tcb.
 * That way, the handler just performs the context switching
 * part, and the scheduling decisions happen in systick or
 * whoever else.
 */
void *pendsv_c_handler(void *context_ptr)
{
  // Store MSP in prev_tcb
  prev_tcb->frame = (uint32_t)context_ptr;

  // Check svc status and store in prev_tcb
  if (get_svc_status())
  {
    prev_tcb->svc_status = KERNEL;
  } else {
    prev_tcb->svc_status = USER;
  }

  // Retrieve current thread's svc status and
  // call function to set appropriate status
  if (current_tcb->svc_status == KERNEL)
  {
    set_svc_status(1);
  }
  else
  {
    set_svc_status(0);
  }

  // Return MSP of current thread so asm handler
  // can restore registers r4-r11, psp, and lr.
  return (void *)current_tcb->frame;
}

// Helper functions
void incr_global_ticks()
{
  global_ticks = global_ticks + 1;
}

/** @brief Default idle function for when the user
 * passes in NULL for the idle function parameter in 
 * thread_init
 */
void default_idle_function() {
  while (1) {
    wait_for_interrupt();
  }
}

/** @brief Updates RUNNABLE and WAITING TCB lists
 * Increments total ticks and T_ticks (for period) for
 * every thread in both lists except for idle thread.
 * (The default thread is not in either list so does not
 * need to be explicitly blocked here)
 *
 * If a new period starts for a waiting thread, it removes
 * the thread from the waiting list and puts it in the
 * runnable list, and also updates the TCB's status from
 * WAITING to RUNNABLE.
 *
 * This function is called by the systick handler on every
 * interrupt to update each thread's status. find_next_thread_to_run
 * is then called on the updated lists to allow for higher priority
 * threads which may have been moved from WAITING to RUNNABLE
 * to run first.
 */
void update_tcb_lists()
{
  // Update period and total ticks counts for
  // tcbs in runnable list.
  tcb_t *tcb = runnable_tcbs;
  while (tcb != NULL)
  {
    if (tcb != idle_tcb)
    {
      tcb->T_ticks = tcb->T_ticks + 1;
    }
    tcb = tcb->next;
  }

  // Update period and total ticks count for tcbs
  // in waiting list. If a waiting tcb's period restarts
  // remove from waiting list and add to runnable list
  tcb = waiting_tcbs;
  tcb_t *prev = NULL;
  int added = 0;
  tcb_t *next = NULL;
  while (tcb != NULL)
  {
    tcb->T_ticks = tcb->T_ticks + 1;
    // If the next period has begun for the thread
    if (tcb->T_ticks >= tcb->T)
    {
      // Remove from waiting list
      if (prev == NULL)
      {
        waiting_tcbs = tcb->next;
      }
      else
      {
        prev->next = tcb->next;
      }

      // Add to runnable list
      tcb->status = RUNNABLE;
      tcb->T_ticks = 0;
      next = tcb->next;
      added = 1;
      add_to_runnable(tcb);
    }
    if (added) {
      added = 0;
      tcb = next;
    } else {
      prev = tcb;
      tcb = tcb->next;
    }
  }
}

/** @brief Schedules the given thread to run
 * The given TCB's status is changed to RUNNING.
 * It then updates the current_tcb and prev_tcb
 * variables and then calls pend_pendSV().
 */
static void schedule_next_thread(tcb_t *next_tcb)
{
  // Update status of next thread
  next_tcb->status = RUNNING;

  // Update prev_tcb and current_tcb variables
  prev_tcb = current_tcb;
  current_tcb = next_tcb;

  // Set PendSV
  pend_pendsv();
}

/** @brief Finds next thread to and schedules it
 * for round robin. Determines if thread goes to runnable
 * or waiting and updates appropriate ticks variables, then
 * calls schedule_next_thread.
 *
 * Note: find_next_thread_to_run may return the thread that is
 * currently running if its the idle tcb, in which case, do not 
 * add it back to the runnable list.
 */
void run_scheduler()
{
  // If a context switch were to happen, determine
  // which thread would run next. The returned TCB is
  // removed from runnable TCBs list and must be added
  // back later if not used.
  uint8_t dont_return_current = 0;
  tcb_t *next_tcb = find_next_thread_to_run(dont_return_current);

  // Update ticks counts for currently running TCB if not idle thread
  if (current_tcb != idle_tcb)
  {
    current_tcb->T_ticks = current_tcb->T_ticks + 1;
    current_tcb->total_ticks = current_tcb->total_ticks + 1;
    current_tcb->C_ticks = current_tcb->C_ticks + 1;
  }

  // Determine if current thread has exhausted allotted C
  // time and schedule next thread if so
  if (current_tcb->C_ticks == current_tcb->C)
  {
    // Reset C_ticks count
    current_tcb->C_ticks = 0;

    // Add tcb to waiting list
    current_tcb->status = WAITING;
    add_to_waiting(current_tcb);

    if (next_tcb == current_tcb) {
      dont_return_current = 1;
      next_tcb = find_next_thread_to_run(dont_return_current);
    }

    // Schedule and call PendSV
    schedule_next_thread(next_tcb);
  }

  // Determine if next thread has a higher priority and
  // schedule thread if so
  else if (next_tcb->priority < current_tcb->priority)
  {
    // Add tcb to runnable list
    current_tcb->status = RUNNABLE;
    add_to_runnable(current_tcb);

    // Schedule and call PendSV
    schedule_next_thread(next_tcb);
  }
  // Otherwise, add next thread back to runnable list if 
  // next thread is not the current thread
  else
  {
    if (next_tcb != current_tcb) {
      next_tcb->status = RUNNABLE;
      add_to_runnable(next_tcb);
    }
  }
}


/** @brief Creates TCB entry for thread
 * Searches through TCB array for the first entry
 * that is not active. Then initializes TCB with priority,
 * T and C inputs and sets all status variables. Frame is
 * initialized to NULL. Must call create_thread_stack_frames
 * after this to initialize the thread's stack frame and
 * pass it into the frame entry of the TCB.
 *
 * Returns the index inside the TCB array that this thread is
 * assigned to.
 *
 * Assumes there is atleast 1 non-active available to be
 * initialized.
 */
static int create_thread_tcb(
    uint32_t priority,
    uint32_t C,
    uint32_t T)
{
  ASSERT(num_tcbs < MAX_THREADS);

  // Find an empty TCB in array
  tcb_t *tcb;
  int idx = 10;
  for (int i = 0; i < MAX_THREADS; i++)
  {
    ASSERT((idx >= 0) && (idx < MAX_THREADS));
    if (tcb_array[i].is_active == 0)
    {
      tcb = &tcb_array[i];
      idx = i;
      break;
    }
  }

  // Initialize TCB entries
  tcb->priority = priority;
  tcb->given_priority = priority;
  tcb->mutex_vector = 0;
  tcb->blocked = 0;
  tcb->is_active = 1;
  tcb->status = RUNNABLE;
  tcb->svc_status = USER;
  tcb->C = C;
  tcb->T = T;
  tcb->T_ticks = 0;
  tcb->C_ticks = 0;
  tcb->total_ticks = 0;
  tcb->frame = (uint32_t)NULL; // Must call create_thread_stack_frames
  tcb->idx = idx;

  ASSERT((idx >= 0) && (idx < MAX_THREADS));
  return idx;
}

/** @brief Initialize Thread stack frame
 * First initializes the thread's kernel stack frame with
 * a struct that mimic's what the frame would have looked like
 * if the thread had been stopped in a context switch. This stack
 * frame is placed at the top of the kernel stack and the thread's
 * TCB frame entry points to this stack frame. exc_return contains
 * the code to return to user mode and use the user stack frame with
 * PSP.
 *
 * Second initializes the thread's user stack frame with an
 * interrupt_stack_frame. This starts off with the function passed
 * into the thread (fn), and its arguments in r0 (vargp).
 */
static void create_thread_stack_frames(
    int tcb_idx,
    void *fn,
    void *vargp)
{
  ASSERT((tcb_idx >= 0) && (tcb_idx < MAX_THREADS));
  ASSERT(((&tcb_array[tcb_idx])->is_active));
  tcb_t *tcb = &tcb_array[tcb_idx];

  // Compute start of thread kernel stack frame
  uint32_t msp = (uint32_t)&__thread_k_stacks_top - (thread_stack_size * tcb_idx);
  // Subtract size of kernel stack frame from stack top
  msp = msp - sizeof(thread_stack_t);

  // Initialize kernel stack frame to point at computed MSP location
  thread_stack_t *k_stack_frame = (thread_stack_t *)msp;
  // Make execution jump to user mode and use PSP in the thread's user stack.
  k_stack_frame->exc_return = LR_RETURN_TO_USER_PSP;
  // Compute start of thread user stack frame and store in PSP
  k_stack_frame->psp = (uint32_t)&__thread_u_stacks_top - (thread_stack_size * tcb_idx);
  // Subtract size of user stack frame from stack top
  k_stack_frame->psp = k_stack_frame->psp - sizeof(interrupt_stack_frame);

  // Store MSP in TCB. This allows the handler to initialize the correct
  // context when pendSV is first called on this thread.
  tcb->frame = msp;

  // Initialize user stack frame (interrupt stack frame) to point to
  // PSP computed above in k_stack_frame and place user
  // stack frame in user stack at PSP. When the exc_return
  // is followed to the user thread, the first thing it does is pop the
  // interrupt_stack_frame that is stored in the user stack by hardware.
  // Because this is the first time we are running the thread, there
  // needs to exist a stack frame to restore after pendSV returns
  interrupt_stack_frame *u_stack_frame = (interrupt_stack_frame*)k_stack_frame->psp;
  u_stack_frame->lr = (uint32_t)&thread_kill; // kill thread when done
  u_stack_frame->pc = (uint32_t)fn;           // place function to start running in pc
  u_stack_frame->xPSR = XPSR_INIT;
  u_stack_frame->r0 = (uint32_t)(vargp); // function argument goes in r0
}

/** @brief Initialize kernel data structures for tracking
 * threads.
 *
 * max_threads input does not include default and idle threads.
 * Actual max number of user threads is 14.
 */
int sys_thread_init(
    uint32_t max_threads,
    uint32_t stack_size,
    void *idle_fn,
    uint32_t max_mutexes)
{

  // System only supports 14 user threads + 1 default thread + 1 idle thread
  if (max_threads > MAX_THREADS) {
    printf("too many threads");
    return -1;
  }

  // Compute actual thread stack size in bytes and error if
  // there's not enough stack space to support the request
  thread_stack_size = 1 << mm_log2ceil_size(stack_size * WORD_SIZE);
  if ((thread_stack_size * max_threads) > MAX_TOTAL_THREAD_STACK) {
    printf("not enough space");
    return -1;
  }

  // Initialize thread global variables
  current_tcb = NULL;
  prev_tcb = NULL;
  waiting_tcbs = NULL;
  runnable_tcbs = NULL;
  for (int i = 0; i < MAX_THREADS; i++)
  {
    tcb_array[i].is_active = 0;
  }
  num_tcbs = 2;
  global_ticks = 0;
  user_max_threads = max_threads;

  // Initialize mutex global variables
  for (int i = 0; i < MAX_MUTEXES; i++) {
    mutex_array[i].prio_ceil = UINT32_MAX;
    mutex_array[i].locked_by = NULL;
    mutex_array[i].index = i;
    mutex_array[i].threads_blocked = 0;
  }
  user_max_mutexes = max_mutexes;

  // If user passes in NULL for idle_fn, assign it to
  // default_idle_function.
  if (idle_fn == NULL) {
    idle_fn = &default_idle_function;
  }

  // Create Idle thread with lowest possible priority
  // and max values for T and C. When running the UB test,
  // test must check for these values and ignore this TCB
  // entry.
  int idle_tcb_idx = create_thread_tcb(
      UINT_MAX8, UINT_MAX32, UINT_MAX32);
  create_thread_stack_frames(idle_tcb_idx, idle_fn, NULL);

  // Initialize idle_tcb global variable
  idle_tcb = &tcb_array[idle_tcb_idx];

  add_to_runnable(idle_tcb);

  // Create Default thread tcb
  // Don't need stack frames for default thread because it is running right
  // now and pendSV will store its stack information when it switches out
  int default_tcb_idx = create_thread_tcb(
      UINT_MAX8, UINT_MAX32, UINT_MAX32);
  // Assign to global variable
  default_tcb = &tcb_array[default_tcb_idx];

  // Set status as DEFAULT (this tcb must never be scheduled by processor)
  default_tcb->status = DEFAULT;

  return 0;
}

static int is_user_tcb(tcb_t *t)
{
  return t->is_active && t != idle_tcb && t != default_tcb;
}

/** @brief do the RT test for the UB test
 */
static int set_is_schedulable(uint32_t C, uint32_t T, uint32_t prio)
{
  uint32_t C_array[MAX_THREADS + 1];
  uint32_t T_array[MAX_THREADS + 1];
  uint32_t P_array[MAX_THREADS + 1];
  int n = 0;

  for (int i = 0; i < MAX_THREADS; i++)
  {
    tcb_t *thread_i = &tcb_array[i];
    if (is_user_tcb(thread_i))
    {
      C_array[n] = thread_i->C;
      T_array[n] = thread_i->T;
      P_array[n] = thread_i->priority;
      n++;
    }
  }

  // new thread in the arrays
  C_array[n] = C;
  T_array[n] = T;
  P_array[n] = prio;
  n++;

  for (int i = 0; i < n; i++)
  {
    uint32_t R = C_array[i];
    uint32_t prev = 0;

    while (R != prev)
    {
      if (R > T_array[i])
        return 0;
      prev = R;
      R = C_array[i];
      for (int j = 0; j < n; j++)
      {
        if (P_array[j] < P_array[i])
          R += ((prev + T_array[j] - 1) / T_array[j]) * C_array[j];
      }
    }
  }
  return 1;
}

/** @brief Create a new thread
 * First check if there is enough space in the tcb_array for
 * a new thread. Then run the UB test with the thread set in the
 * tcb_array (excluding entries for the default and idle threads)
 * and include the C and T for the new thread. If the new thread
 * set is schedulable, fill out an entry in the tcb entry for
 * the new thread and initialize the user and kernel stack spaces
 * with the appropriate starting stack frames so that pendSV can
 * correctly initialize the thread.
 *
 * If the thread is not schedulable or there is not enough space
 * in the tcb_array, returns -1 else returns 0
 */
int sys_thread_create(
    void *fn,
    uint32_t prio,
    uint32_t C,
    uint32_t T,
    void *vargp)
{
  // Check if there is enough space in tcb_array
  if (num_tcbs + 1 > MAX_THREADS)
    return -1;
  
  // Check if num threads does not exceed user defined max
  if ((num_tcbs-2)+1 > user_max_threads)
    return -1;

  // Check for unique static priority level
  for (int i = 0; i < MAX_THREADS; i++) {
    tcb_t *tcb = &tcb_array[i];
    if (tcb->is_active && (tcb->priority == prio)) {
      return -1;
    }
  } 
  
  // div by 0 check
  if (T == 0 || C == 0 || C > T)
    return -1;

  uint32_t user_thread_count = (num_tcbs - 2) + 1;

  // UB test start
  double UB_test = ((double)C) / ((double)T);

  for (int i = 0; i < MAX_THREADS; i++)
  {
    if (is_user_tcb(&tcb_array[i]))
    {
      UB_test += (double)(&tcb_array[i])->C / (float)(&tcb_array[i])->T;
    }
  }

  if (UB_test > ub_table[user_thread_count])
    return -1;

  if(!(UB_test <= 1.0 && set_is_schedulable(C, T, prio)))
    return -1;

  // UB test end

  //  Create tcb entry and thread stack frames
  int tcb_idx = create_thread_tcb(prio, C, T);
  create_thread_stack_frames(tcb_idx, fn, vargp);

  add_to_runnable(&tcb_array[tcb_idx]);

  // Increment num_tcbs
  num_tcbs = num_tcbs + 1;

  return 0;
}

/** @brief starts off the scheduler setting up 
 * the default and then scheduling the appropriate thread
 */
int sys_scheduler_start(uint32_t frequency)
{
  // Set current_tcb to default
  current_tcb = default_tcb;

  // Find first thread to run
  uint8_t dont_return_current = 0;
  tcb_t *thread = find_next_thread_to_run(dont_return_current);

  // Initialize systick timer with frequency
  systick_init(frequency);

  // Schedule thread
  schedule_next_thread(thread);

  return 0;
}

/** @brief Returns priority of current thread that
 * is currently RUNNING
 */
uint32_t sys_get_priority()
{
  return current_tcb->priority;
}

/** @brief Returns global time since systick began
 * (mod UINT_MAX32)
 */
uint32_t sys_get_time()
{
  return global_ticks;
}

/** @brief Returns total elapsed time in ticks for the
 * current RUNNING thread (since its first every period)
 */
uint32_t sys_thread_time()
{
  return current_tcb->total_ticks;
}

/** @brief Kill the current thread
 * Marks the current thread's TCB as not active,
 * decrements num_tcbs, then finds the next thread to 
 * schedule and schedules it. if the idle thread kills
 * itself, runs default thread, and if default thread
 * kills itself, then aborts program and calls sys_exit()
 */
void sys_thread_kill()
{

  if (current_tcb == idle_tcb) {
    // if idle thread kills itself, schedule default thread
    schedule_next_thread(default_tcb);
  } else if (current_tcb == default_tcb) {
    // if default thread kills itself, then abort program
    sys_exit(-1);
  } else {
    // Mark TCB entry as not active. If thread create
    // is called again, a new thread will be able to use
    // this index of the tcb_array.
    current_tcb->is_active = 0;

    // Decrement num_tcbs
    num_tcbs--;

    // Find next thread to run
    uint8_t dont_return_current = 0;
    tcb_t *thread = find_next_thread_to_run(dont_return_current);

    // Schedule next thread
    schedule_next_thread(thread);
  }
}

/** @brief Moves thread to WAITING TCBs list
 * When a thread has completed its task for that period
 * it moves itself to the WAITING list by calling this function.
 * This function then finds the next thread to schedule, 
 * updates the C_ticks and status of the current tcb, then
 * schedules the next thread.
 */
void sys_wait_until_next_period()
{
  // Do nothing for the idle thread
  if (current_tcb == idle_tcb) return;
  uint8_t dont_return_current = 0;
  tcb_t* next_tcb = find_next_thread_to_run(dont_return_current);

  //reset counter for it
  current_tcb->C_ticks = 0; 
  
  //Add current thread to waiting tcbs list
  current_tcb->status=WAITING;
  add_to_waiting(current_tcb);

  if (next_tcb == current_tcb) {
    dont_return_current = 1;
    next_tcb = find_next_thread_to_run(dont_return_current);
  }

  //Schedule next thread
  schedule_next_thread(next_tcb);
}

kmutex_t *sys_mutex_init(uint32_t max_prio){
	for (int i=0; i<32; i++){
		if(mutex_array[i].prio_ceil == UINT32_MAX){
			mutex_array[i].prio_ceil = max_prio;
			mutex_vec |= 1<<i;
			return &mutex_array[i];
		}
	}
  sys_exit(-1);
  return NULL; // never happen
}

void sys_mutex_lock(kmutex_t *mutex) {
  if (mutex->locked_by == current_tcb) {
    printf("Thread already holds this mutex.");
    return;
  }

  if (mutex->prio_ceil > current_tcb->given_priority) {
    sys_thread_kill();
    return;
  }
  current_tcb->blocked = 1;
  mutex->threads_blocked |= 1 << current_tcb->idx;
  while (mutex->locked_by != NULL) {
    uint8_t dont_return_current = 0;
    tcb_t *next_tcb = find_next_thread_to_run(dont_return_current); 
    if (next_tcb != current_tcb) {
      current_tcb->status = RUNNABLE;
      add_to_runnable(current_tcb);
      schedule_next_thread(next_tcb);
    } else {
      printf("same thread!!!!");
    }
  }
  mutex->locked_by = current_tcb;
  uint32_t vec = current_tcb->mutex_vector;
  uint32_t max_prio = mutex->prio_ceil;
  for (int i = 0; i < 32; i++) {
    if (vec & 1) {
      if (mutex_array[i].prio_ceil < max_prio){
        max_prio = mutex_array[i].prio_ceil;
      }
    }
    vec >>= 1;
  }
  current_tcb->priority = max_prio;
  current_tcb->mutex_vector |= 1<<mutex->index;
  current_tcb->blocked = 0;
}

void sys_mutex_unlock(kmutex_t *mutex){


  if (mutex->locked_by == NULL) {
    printk("unlocking an unlocked mutex");
  }
  mutex->locked_by = NULL;
  current_tcb->mutex_vector &= ~(1<<mutex->index);
  uint32_t vec = current_tcb->mutex_vector;
  uint32_t max_prio = current_tcb->given_priority;//otherwise thread is killed
  for (int i = 0; i < 32; i++) {
    if (vec & 1) {
      if (mutex_array[i].prio_ceil < max_prio){
        max_prio = mutex_array[i].prio_ceil;
      }
    }
    vec >>= 1;
  }

  //stuff to unblock!
  vec = mutex->threads_blocked;

  uint32_t max_prio_of_blocked = UINT32_MAX;
  tcb_t *best_blocked = NULL;
  
  for(int i=0; i<16; i++){
    if (vec & 1) {
      if (tcb_array[i].given_priority < max_prio_of_blocked){

        max_prio_of_blocked = tcb_array[i].given_priority;

        best_blocked = &tcb_array[i];

      }
    }
    vec >>= 1;
  }
  if(best_blocked != NULL){
    best_blocked->blocked = 0;
    mutex->threads_blocked &=  ~(1<<best_blocked->idx);
  }
  //end stuff to unblock!

  current_tcb->priority = max_prio;
  uint8_t dont_return_current = 0;
    tcb_t *next_tcb = find_next_thread_to_run(dont_return_current); 
    if (next_tcb != current_tcb) {
      current_tcb->status = RUNNABLE;
      add_to_runnable(current_tcb);
      schedule_next_thread(next_tcb);
    }
}
