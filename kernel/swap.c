// Global swap area implementation using memory simulation
// Used to store swapped-out pages from mmap regions

#include "include/types.h"
#include "include/param.h"
#include "include/riscv.h"
#include "include/spinlock.h"
#include "include/swap.h"
#include "include/string.h"
#include "include/printf.h"

// Global swap area
static struct SwapSlot swap_slots[MAX_SWAP_SLOTS];

// Lock for swap area to ensure thread safety
static struct spinlock swap_lock;

// Global time counter for FIFO and LRU algorithms
static uint64 swap_time_counter = 0;

// Initialize global swap area
void swap_init(void)
{
    initlock(&swap_lock, "swap");

    // Initialize all slots as free
    for (int i = 0; i < MAX_SWAP_SLOTS; i++) {
        swap_slots[i].state = SLOT_FREE;
        swap_slots[i].owner_pid = -1;
        swap_slots[i].va = 0;
        memset(swap_slots[i].data, 0, PGSIZE);
    }

    #ifdef DEBUG
    printf("swap_init: initialized %d swap slots\n", MAX_SWAP_SLOTS);
    #endif
}

// Allocate a free swap slot
// Returns slot index on success, -1 on failure
int alloc_swap_slot(void)
{
    int slot_idx = -1;

    acquire(&swap_lock);

    // Linear search for first free slot
    for (int i = 0; i < MAX_SWAP_SLOTS; i++) {
        if (swap_slots[i].state == SLOT_FREE) {
            swap_slots[i].state = SLOT_USED;
            swap_slots[i].owner_pid = -1;
            swap_slots[i].va = 0;
            slot_idx = i;
            break;
        }
    }

    release(&swap_lock);

    #ifdef DEBUG
    if (slot_idx >= 0) {
        printf("alloc_swap_slot: allocated slot %d\n", slot_idx);
    } else {
        printf("alloc_swap_slot: no free slot available\n");
    }
    #endif

    return slot_idx;
}

// Free a swap slot
void free_swap_slot(int slot_idx)
{
    if (slot_idx < 0 || slot_idx >= MAX_SWAP_SLOTS) {
        printf("free_swap_slot: invalid slot index %d\n", slot_idx);
        return;
    }

    acquire(&swap_lock);

    if (swap_slots[slot_idx].state == SLOT_USED) {
        swap_slots[slot_idx].state = SLOT_FREE;
        swap_slots[slot_idx].owner_pid = -1;
        swap_slots[slot_idx].va = 0;
        // Clear data to prevent information leakage
        memset(swap_slots[slot_idx].data, 0, PGSIZE);

        #ifdef DEBUG
        printf("free_swap_slot: freed slot %d\n", slot_idx);
        #endif
    }

    release(&swap_lock);
}

// Write page content to swap slot (swap out operation)
void swap_write(int slot_idx, char *data)
{
    if (slot_idx < 0 || slot_idx >= MAX_SWAP_SLOTS) {
        printf("swap_write: invalid slot index %d\n", slot_idx);
        return;
    }

    if (data == 0) {
        printf("swap_write: null data pointer\n");
        return;
    }

    acquire(&swap_lock);

    if (swap_slots[slot_idx].state != SLOT_USED) {
        release(&swap_lock);
        printf("swap_write: slot %d is not allocated\n", slot_idx);
        return;
    }

    // Copy page data to swap area
    memmove(swap_slots[slot_idx].data, data, PGSIZE);

    release(&swap_lock);

    #ifdef DEBUG
    printf("swap_write: wrote page to slot %d\n", slot_idx);
    #endif
}

// Read page content from swap slot (swap in operation)
void swap_read(int slot_idx, char *data)
{
    if (slot_idx < 0 || slot_idx >= MAX_SWAP_SLOTS) {
        printf("swap_read: invalid slot index %d\n", slot_idx);
        return;
    }

    if (data == 0) {
        printf("swap_read: null data pointer\n");
        return;
    }

    acquire(&swap_lock);

    if (swap_slots[slot_idx].state != SLOT_USED) {
        release(&swap_lock);
        printf("swap_read: slot %d is not allocated\n", slot_idx);
        return;
    }

    // Copy data from swap area to target page
    memmove(data, swap_slots[slot_idx].data, PGSIZE);

    release(&swap_lock);

    #ifdef DEBUG
    printf("swap_read: read page from slot %d\n", slot_idx);
    #endif
}

// Set slot owner information
void swap_set_owner(int slot_idx, int pid, uint64 va)
{
    if (slot_idx < 0 || slot_idx >= MAX_SWAP_SLOTS) {
        printf("swap_set_owner: invalid slot index %d\n", slot_idx);
        return;
    }

    acquire(&swap_lock);

    if (swap_slots[slot_idx].state == SLOT_USED) {
        swap_slots[slot_idx].owner_pid = pid;
        swap_slots[slot_idx].va = va;

        #ifdef DEBUG
        printf("swap_set_owner: slot %d -> pid %d, va %p\n", slot_idx, pid, va);
        #endif
    }

    release(&swap_lock);
}

// Free all swap slots belonging to a process
// Called when process exits
void free_proc_swap_slots(int pid)
{
    acquire(&swap_lock);

    int freed_count = 0;
    for (int i = 0; i < MAX_SWAP_SLOTS; i++) {
        if (swap_slots[i].state == SLOT_USED && swap_slots[i].owner_pid == pid) {
            swap_slots[i].state = SLOT_FREE;
            swap_slots[i].owner_pid = -1;
            swap_slots[i].va = 0;
            memset(swap_slots[i].data, 0, PGSIZE);
            freed_count++;
        }
    }

    release(&swap_lock);

    #ifdef DEBUG
    if (freed_count > 0) {
        printf("free_proc_swap_slots: freed %d slots for pid %d\n", freed_count, pid);
    }
    #endif
}

// Get current time for FIFO and LRU algorithms
// Returns monotonically increasing timestamp
uint64 get_swap_time(void)
{
    uint64 time;

    acquire(&swap_lock);
    time = ++swap_time_counter;
    release(&swap_lock);

    return time;
}

// Get slot pointer for debugging and advanced operations
struct SwapSlot* get_swap_slot(int slot_idx)
{
    if (slot_idx < 0 || slot_idx >= MAX_SWAP_SLOTS) {
        return 0;
    }
    return &swap_slots[slot_idx];
}

// Get count of used slots
int swap_used_count(void)
{
    int count = 0;

    acquire(&swap_lock);

    for (int i = 0; i < MAX_SWAP_SLOTS; i++) {
        if (swap_slots[i].state == SLOT_USED) {
            count++;
        }
    }

    release(&swap_lock);

    return count;
}
