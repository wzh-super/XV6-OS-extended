#ifndef __PROC_H
#define __PROC_H

#include "param.h"
#include "riscv.h"
#include "types.h"
#include "spinlock.h"
#include "file.h"
#include "fat32.h"
#include "trap.h"

#define MAX_VMA 16  // 每个进程最多16个映射区域
#define MAX_VMA_PAGES 64  // 每个VMA区域最多页面数

// 页面状态
#define PAGE_UNUSED     0  // 页面未使用（未分配）
#define PAGE_IN_MEM     1  // 页面在内存中
#define PAGE_IN_SWAP    2  // 页面在交换区中

// 页面信息结构
struct PageInfo {
  uint64 va;           // 页面虚拟地址
  int state;           // 页面状态：PAGE_UNUSED, PAGE_IN_MEM, PAGE_IN_SWAP
  int swap_slot;       // 在交换区中的slot索引（-1表示不在交换区）
  uint64 enter_time;   // 进入内存的时间（用于FIFO）
  uint64 access_time;  // 最后访问时间（用于LRU）
};

struct VMA {
  uint64 vm_start;
  uint64 vm_end;
  int prot;
  int flags;
  uint64 vm_off;
  struct VMA *vm_next, *vm_prev;

  // 页面交换相关
  int num_pages;       // VMA包含的页面数
  struct PageInfo pages[MAX_VMA_PAGES];  // 每个页面的信息
};

// Saved registers for kernel context switches.
struct context {
  uint64 ra;
  uint64 sp;

  // callee-saved
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

// Per-CPU state.
struct cpu {
  struct proc *proc;          // The process running on this cpu, or null.
  struct context context;     // swtch() here to enter scheduler().
  int noff;                   // Depth of push_off() nesting.
  int intena;                 // Were interrupts enabled before push_off()?
};

extern struct cpu cpus[NCPU];

enum procstate { UNUSED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

// Per-process state
struct proc {
  struct spinlock lock;

  // p->lock must be held when using these:
  enum procstate state;        // Process state
  struct proc *parent;         // Parent process
  void *chan;                  // If non-zero, sleeping on chan
  int killed;                  // If non-zero, have been killed
  int xstate;                  // Exit status to be returned to parent's wait
  int pid;                     // Process ID

  // these are private to the process, so p->lock need not be held.
  uint64 kstack;               // Virtual address of kernel stack
  uint64 sz;                   // Size of process memory (bytes)
  pagetable_t pagetable;       // User page table
  pagetable_t kpagetable;      // Kernel page table
  struct trapframe *trapframe; // data page for trampoline.S
  struct context context;      // swtch() here to run process
  struct file *ofile[NOFILE];  // Open files
  struct dirent *cwd;          // Current directory
  char name[16];               // Process name (debugging)
  int tmask;                    // trace mask
  struct VMA head;

  // 页面交换相关字段
  int max_page_in_mem;         // mmap区域最多允许的内存页面数（0表示不限制）
  int page_swap_count;         // mmap区域发生的换出次数
  int cur_pages_in_mem;        // 当前在内存中的mmap页面数
};

void            reg_info(void);
int             cpuid(void);
void            exit(int);
int             fork(void);
int             growproc(int);
pagetable_t     proc_pagetable(struct proc *);
void            proc_freepagetable(pagetable_t, uint64);
int             kill(int);
struct cpu*     mycpu(void);
struct cpu*     getmycpu(void);
struct proc*    myproc();
void            procinit(void);
void            scheduler(void) __attribute__((noreturn));
void            sched(void);
void            setproc(struct proc*);
void            sleep(void*, struct spinlock*);
void            userinit(void);
int             wait(uint64);
void            wakeup(void*);
void            yield(void);
int             either_copyout(int user_dst, uint64 dst, void *src, uint64 len);
int             either_copyin(void *dst, int user_src, uint64 src, uint64 len);
void            procdump(void);
uint64          procnum(void);
void            test_proc_init(int);
struct VMA*     allocshare();
void            freeshare(struct VMA *vma);

#endif