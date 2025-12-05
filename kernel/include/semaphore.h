#ifndef __SEMAPHORE_H
#define __SEMAPHORE_H

#include "spinlock.h"

#define MAX_SEMAPHORES 64

// Semaphore structure
struct semaphore {
  int value;             // Current value of the semaphore
  int used;              // Whether this semaphore slot is in use
  struct spinlock lock;  // Spinlock protecting this semaphore
  char name[16];         // Name for debugging
};

// Semaphore operations
void seminit(void);                  // Initialize semaphore subsystem
int sem_create(int value);           // Create a new semaphore with initial value
int sem_destroy(int sem_id);         // Destroy a semaphore
int sem_p(int sem_id);               // P operation (wait/decrement)
int sem_v(int sem_id);               // V operation (signal/increment)

#endif
