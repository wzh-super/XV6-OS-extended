// Semaphore implementation for xv6-k210
// Based on sleep/wakeup mechanism

#include "include/types.h"
#include "include/param.h"
#include "include/spinlock.h"
#include "include/proc.h"
#include "include/semaphore.h"
#include "include/printf.h"
#include "include/string.h"

// Global semaphore table
struct semaphore semaphores[MAX_SEMAPHORES];

// Global lock for semaphore table allocation
struct spinlock sem_table_lock;

// Initialize semaphore subsystem
void
seminit(void)
{
  initlock(&sem_table_lock, "sem_table");
  for (int i = 0; i < MAX_SEMAPHORES; i++) {
    semaphores[i].used = 0;
    semaphores[i].value = 0;
    initlock(&semaphores[i].lock, "sem");
  }
  #ifdef DEBUG
  printf("seminit\n");
  #endif
}

// Create a new semaphore with initial value
// Returns semaphore id on success, -1 on failure
int
sem_create(int value)
{
  if (value < 0) {
    return -1;
  }

  acquire(&sem_table_lock);

  // Find an unused slot
  int sem_id = -1;
  for (int i = 0; i < MAX_SEMAPHORES; i++) {
    if (!semaphores[i].used) {
      sem_id = i;
      semaphores[i].used = 1;
      semaphores[i].value = value;
      break;
    }
  }

  release(&sem_table_lock);

  return sem_id;
}

// Destroy a semaphore
// Returns 0 on success, -1 on failure
int
sem_destroy(int sem_id)
{
  if (sem_id < 0 || sem_id >= MAX_SEMAPHORES) {
    return -1;
  }

  acquire(&sem_table_lock);

  if (!semaphores[sem_id].used) {
    release(&sem_table_lock);
    return -1;
  }

  semaphores[sem_id].used = 0;
  semaphores[sem_id].value = 0;

  release(&sem_table_lock);

  return 0;
}

// P operation (wait/decrement)
// Decrements the semaphore value. If value becomes negative, sleep.
// Returns 0 on success, -1 on failure
int
sem_p(int sem_id)
{
  if (sem_id < 0 || sem_id >= MAX_SEMAPHORES) {
    return -1;
  }

  struct semaphore *sem = &semaphores[sem_id];

  acquire(&sem->lock);

  if (!sem->used) {
    release(&sem->lock);
    return -1;
  }

  // Decrement value and check if we need to sleep
  sem->value--;
  while (sem->value < 0) {
    // Sleep on this semaphore, waiting to be woken up
    sleep(sem, &sem->lock);
  }

  release(&sem->lock);

  return 0;
}

// V operation (signal/increment)
// Increments the semaphore value. If processes are waiting, wake one up.
// Returns 0 on success, -1 on failure
int
sem_v(int sem_id)
{
  if (sem_id < 0 || sem_id >= MAX_SEMAPHORES) {
    return -1;
  }

  struct semaphore *sem = &semaphores[sem_id];

  acquire(&sem->lock);

  if (!sem->used) {
    release(&sem->lock);
    return -1;
  }

  // Increment value
  sem->value++;

  // Wake up any processes waiting on this semaphore
  wakeup(sem);

  release(&sem->lock);

  return 0;
}
