// Global swap area implementation using memory simulation
// Used to store swapped-out pages from mmap regions

#include "include/types.h"
#include "include/param.h"
#include "include/riscv.h"
#include "include/spinlock.h"
#include "include/swap.h"
#include "include/string.h"
#include "include/printf.h"
#include "include/proc.h"
#include "include/vm.h"
#include "include/kalloc.h"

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

// ============ Helper functions ============

// Find PageInfo for a given virtual address in a VMA
struct PageInfo* find_page_info(struct VMA *vma, uint64 va)
{
    if (vma == 0) return 0;

    va = PGROUNDDOWN(va);

    for (int i = 0; i < vma->num_pages; i++) {
        if (vma->pages[i].va == va) {
            return &vma->pages[i];
        }
    }
    return 0;
}

// Initialize PageInfo array for a VMA
void init_vma_pages(struct VMA *vma)
{
    if (vma == 0) return;

    uint64 va = PGROUNDDOWN(vma->vm_start);
    uint64 end = PGROUNDUP(vma->vm_end);
    int num_pages = (end - va) / PGSIZE;

    if (num_pages > MAX_VMA_PAGES) {
        num_pages = MAX_VMA_PAGES;
    }

    vma->num_pages = num_pages;

    for (int i = 0; i < num_pages; i++) {
        vma->pages[i].va = va + i * PGSIZE;
        vma->pages[i].state = PAGE_UNUSED;
        vma->pages[i].swap_slot = -1;
        vma->pages[i].enter_time = 0;
        vma->pages[i].access_time = 0;
    }
}

// Update page access time (for LRU)
void update_page_access_time(struct PageInfo *page)
{
    if (page == 0) return;
    page->access_time = get_swap_time();
}

// ============ FIFO page replacement algorithm ============

// Select victim page using FIFO algorithm
// Finds the page with the earliest enter_time among all in-memory pages
struct PageInfo* select_victim_page_fifo(struct proc *p, struct VMA **victim_vma)
{
    if (p == 0 || victim_vma == 0) return 0;

    struct PageInfo *victim = 0;
    uint64 earliest_time = ~0ULL;  // Maximum uint64 value
    *victim_vma = 0;

    // Iterate through all VMAs of the process
    for (struct VMA *vma = p->head.vm_next; vma != &p->head; vma = vma->vm_next) {
        // Iterate through all pages in this VMA
        for (int i = 0; i < vma->num_pages; i++) {
            struct PageInfo *page = &vma->pages[i];

            // Only consider pages that are in memory
            if (page->state == PAGE_IN_MEM) {
                // FIFO: select the page with earliest enter_time
                if (page->enter_time < earliest_time) {
                    earliest_time = page->enter_time;
                    victim = page;
                    *victim_vma = vma;
                }
            }
        }
    }

    #ifdef DEBUG
    if (victim) {
        printf("select_victim_page_fifo: selected page va=%p, enter_time=%d\n",
               victim->va, victim->enter_time);
    } else {
        printf("select_victim_page_fifo: no victim found\n");
    }
    #endif

    return victim;
}

// Swap out a page from memory to swap area
// 1. Allocate a swap slot
// 2. Copy page content to swap slot
// 3. Update page table (unmap the page)
// 4. Free physical memory
// 5. Update PageInfo state
int swap_out(struct proc *p, struct VMA *vma, struct PageInfo *page)
{
    if (p == 0 || vma == 0 || page == 0) {
        return -1;
    }

    if (page->state != PAGE_IN_MEM) {
        printf("swap_out: page not in memory\n");
        return -1;
    }

    uint64 va = page->va;

    // 1. Allocate a swap slot
    int slot_idx = alloc_swap_slot();
    if (slot_idx < 0) {
        printf("swap_out: failed to allocate swap slot\n");
        return -1;
    }

    // 2. Get physical address of the page
    pte_t *pte = walk(p->pagetable, va, 0);
    if (pte == 0 || (*pte & PTE_V) == 0) {
        printf("swap_out: page not mapped, va=%p\n", va);
        free_swap_slot(slot_idx);
        return -1;
    }

    uint64 pa = PTE2PA(*pte);

    // 3. Copy page content to swap slot
    swap_write(slot_idx, (char*)pa);
    swap_set_owner(slot_idx, p->pid, va);

    // 4. Unmap from user page table
    *pte = 0;

    // 5. Unmap from kernel page table
    pte_t *kpte = walk(p->kpagetable, va, 0);
    if (kpte && (*kpte & PTE_V)) {
        *kpte = 0;
    }

    // 6. Free physical memory
    kfree((void*)pa);

    // 7. Update PageInfo
    page->state = PAGE_IN_SWAP;
    page->swap_slot = slot_idx;

    // 8. Update process statistics
    p->cur_pages_in_mem--;
    p->page_swap_count++;

    // Flush TLB
    sfence_vma();

    #ifdef DEBUG
    printf("swap_out: swapped out page va=%p to slot %d, pid=%d\n", va, slot_idx, p->pid);
    #endif

    return 0;
}

// Swap in a page from swap area to memory
// 1. Allocate physical memory
// 2. Read page content from swap slot
// 3. Map the page in page table
// 4. Free swap slot
// 5. Update PageInfo state
int swap_in(struct proc *p, struct VMA *vma, struct PageInfo *page)
{
    if (p == 0 || vma == 0 || page == 0) {
        return -1;
    }

    if (page->state != PAGE_IN_SWAP) {
        printf("swap_in: page not in swap area\n");
        return -1;
    }

    int slot_idx = page->swap_slot;
    if (slot_idx < 0) {
        printf("swap_in: invalid swap slot\n");
        return -1;
    }

    uint64 va = page->va;

    // 1. Allocate physical memory
    char *mem = kalloc();
    if (mem == 0) {
        printf("swap_in: failed to allocate memory\n");
        return -1;
    }

    // 2. Read page content from swap slot
    swap_read(slot_idx, mem);

    // 3. Build page permissions
    int perm = PTE_U;
    if (vma->prot & PROT_READ) perm |= PTE_R;
    if (vma->prot & PROT_WRITE) perm |= PTE_W;
    if (vma->prot & PROT_EXEC) perm |= PTE_X;

    // 4. Map in user page table
    if (mappages(p->pagetable, va, PGSIZE, (uint64)mem, perm) != 0) {
        printf("swap_in: failed to map user page\n");
        kfree(mem);
        return -1;
    }

    // 5. Map in kernel page table
    if (mappages(p->kpagetable, va, PGSIZE, (uint64)mem, perm & ~PTE_U) != 0) {
        printf("swap_in: failed to map kernel page\n");
        // Unmap from user page table
        pte_t *pte = walk(p->pagetable, va, 0);
        if (pte) *pte = 0;
        kfree(mem);
        return -1;
    }

    // 6. Free swap slot
    free_swap_slot(slot_idx);

    // 7. Update PageInfo
    page->state = PAGE_IN_MEM;
    page->swap_slot = -1;
    page->enter_time = get_swap_time();
    page->access_time = page->enter_time;

    // 8. Update process statistics
    p->cur_pages_in_mem++;

    // Flush TLB
    sfence_vma();

    #ifdef DEBUG
    printf("swap_in: swapped in page va=%p from slot %d, pid=%d\n", va, slot_idx, p->pid);
    #endif

    return 0;
}

// ============ LRU page replacement algorithm ============

// Select victim page using LRU algorithm
// Finds the page with the earliest access_time among all in-memory pages
struct PageInfo* select_victim_page_lru(struct proc *p, struct VMA **victim_vma)
{
    if (p == 0 || victim_vma == 0) return 0;

    struct PageInfo *victim = 0;
    uint64 earliest_access = ~0ULL;  // Maximum uint64 value
    *victim_vma = 0;

    // Iterate through all VMAs of the process
    for (struct VMA *vma = p->head.vm_next; vma != &p->head; vma = vma->vm_next) {
        // Iterate through all pages in this VMA
        for (int i = 0; i < vma->num_pages; i++) {
            struct PageInfo *page = &vma->pages[i];

            // Only consider pages that are in memory
            if (page->state == PAGE_IN_MEM) {
                // LRU: select the page with earliest access_time
                if (page->access_time < earliest_access) {
                    earliest_access = page->access_time;
                    victim = page;
                    *victim_vma = vma;
                }
            }
        }
    }

    #ifdef DEBUG
    if (victim) {
        printf("select_victim_page_lru: selected page va=%p, access_time=%d\n",
               victim->va, victim->access_time);
    } else {
        printf("select_victim_page_lru: no victim found\n");
    }
    #endif

    return victim;
}
