// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.


#include "include/types.h"
#include "include/param.h"
#include "include/memlayout.h"
#include "include/riscv.h"
#include "include/spinlock.h"
#include "include/kalloc.h"
#include "include/string.h"
#include "include/printf.h"

void freerange(void *pa_start, void *pa_end);

extern char kernel_end[]; // first address after kernel.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
  uint64 npage;        // number of free pages
  uint64 total_pages;  // total number of physical pages
} kmem;

// Reference counting for COW
// Index by physical page number (pa >> 12)
#define PA_TO_IDX(pa) (((uint64)(pa) >> 12) & 0xFFFF)
struct {
  struct spinlock lock;
  int refcnt[65536];  // Support up to 256MB of physical memory
} pageref;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&pageref.lock, "pageref");
  kmem.freelist = 0;
  kmem.npage = 0;
  kmem.total_pages = 0;
  // Initialize all reference counts to 0
  for(int i = 0; i < 65536; i++)
    pageref.refcnt[i] = 0;
  freerange(kernel_end, (void*)PHYSTOP);
  // After freerange, all pages are in freelist, so total = npage
  kmem.total_pages = kmem.npage;
  #ifdef DEBUG
  printf("kernel_end: %p, phystop: %p\n", kernel_end, (void*)PHYSTOP);
  printf("kinit: total_pages=%d\n", kmem.total_pages);
  #endif
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < kernel_end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Decrement reference count
  acquire(&pageref.lock);
  int idx = PA_TO_IDX(pa);
  if(pageref.refcnt[idx] > 0) {
    pageref.refcnt[idx]--;
  }
  int refcnt = pageref.refcnt[idx];
  release(&pageref.lock);

  // Only free if reference count reaches 0
  if(refcnt > 0)
    return;

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  kmem.npage++;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r) {
    kmem.freelist = r->next;
    kmem.npage--;
  }
  release(&kmem.lock);

  if(r) {
    memset((char*)r, 5, PGSIZE); // fill with junk
    // Set reference count to 1
    acquire(&pageref.lock);
    pageref.refcnt[PA_TO_IDX(r)] = 1;
    release(&pageref.lock);
  }
  return (void*)r;
}

uint64
freemem_amount(void)
{
  return kmem.npage << PGSHIFT;
}

// Get the number of allocated physical pages
uint64
get_allocated_pages(void)
{
  uint64 allocated;
  acquire(&kmem.lock);
  allocated = kmem.total_pages - kmem.npage;
  release(&kmem.lock);
  return allocated;
}

// Increment reference count for a physical page (for COW)
void
incref(void *pa)
{
  if((uint64)pa % PGSIZE != 0 || (char*)pa < kernel_end || (uint64)pa >= PHYSTOP)
    panic("incref");

  acquire(&pageref.lock);
  pageref.refcnt[PA_TO_IDX(pa)]++;
  release(&pageref.lock);
}

// Get reference count for a physical page
int
getref(void *pa)
{
  if((uint64)pa % PGSIZE != 0 || (char*)pa < kernel_end || (uint64)pa >= PHYSTOP)
    return 0;

  acquire(&pageref.lock);
  int ref = pageref.refcnt[PA_TO_IDX(pa)];
  release(&pageref.lock);
  return ref;
}
