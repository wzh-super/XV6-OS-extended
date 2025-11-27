#ifndef __SWAP_H
#define __SWAP_H

#include "types.h"
#include "riscv.h"
#include "spinlock.h"

// Forward declarations
struct proc;
struct VMA;
struct PageInfo;

// Global swap area configuration
#define MAX_SWAP_SLOTS 256  // Maximum number of swap slots
#define SWAP_SLOT_SIZE 4096 // Size of each slot (PGSIZE)

// Slot states
#define SLOT_FREE   0   // Free
#define SLOT_USED   1   // Used

// Global swap slot structure
struct SwapSlot {
    int state;           // State: SLOT_FREE or SLOT_USED
    int owner_pid;       // PID of process owning this slot
    uint64 va;           // Corresponding virtual address
    char data[PGSIZE];   // Page-sized data storage
};

// ============ Basic swap operations ============

// Initialize swap area
void swap_init(void);

// Allocate a free swap slot, returns slot index, -1 on failure
int alloc_swap_slot(void);

// Free a swap slot
void free_swap_slot(int slot_idx);

// Write page content to swap slot
void swap_write(int slot_idx, char *data);

// Read page content from swap slot
void swap_read(int slot_idx, char *data);

// Free all swap slots belonging to a process
void free_proc_swap_slots(int pid);

// Set slot owner information
void swap_set_owner(int slot_idx, int pid, uint64 va);

// Get current time for FIFO and LRU
uint64 get_swap_time(void);

// Get slot pointer (for debugging)
struct SwapSlot* get_swap_slot(int slot_idx);

// Get count of used slots
int swap_used_count(void);

// ============ FIFO page replacement algorithm ============

// Select victim page using FIFO algorithm
// Returns PageInfo pointer of the victim page, NULL if no suitable page found
// Also sets *victim_vma to the VMA containing the victim page
struct PageInfo* select_victim_page_fifo(struct proc *p, struct VMA **victim_vma);

// Swap out a page from memory to swap area
// Returns 0 on success, -1 on failure
int swap_out(struct proc *p, struct VMA *vma, struct PageInfo *page);

// Swap in a page from swap area to memory
// Returns 0 on success, -1 on failure
int swap_in(struct proc *p, struct VMA *vma, struct PageInfo *page);

// ============ LRU page replacement algorithm ============

// Select victim page using LRU algorithm
// Returns PageInfo pointer of the victim page, NULL if no suitable page found
struct PageInfo* select_victim_page_lru(struct proc *p, struct VMA **victim_vma);

// ============ Helper functions ============

// Find PageInfo for a given virtual address in a VMA
struct PageInfo* find_page_info(struct VMA *vma, uint64 va);

// Initialize PageInfo array for a VMA
void init_vma_pages(struct VMA *vma);

// Update page access time (for LRU)
void update_page_access_time(struct PageInfo *page);

#endif
