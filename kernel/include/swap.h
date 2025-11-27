#ifndef __SWAP_H
#define __SWAP_H

#include "types.h"
#include "riscv.h"
#include "spinlock.h"

// 全局交换区配置
#define MAX_SWAP_SLOTS 256  // 交换区最大slot数量
#define SWAP_SLOT_SIZE 4096 // 每个slot大小（PGSIZE）

// Slot状态
#define SLOT_FREE   0   // 空闲
#define SLOT_USED   1   // 已使用

// 全局交换区的slot结构
struct SwapSlot {
    int state;           // 状态: SLOT_FREE 或 SLOT_USED
    int owner_pid;       // 拥有该slot的进程PID
    uint64 va;           // 对应的虚拟地址
    char data[PGSIZE];   // 存放一个页面大小的数据
};

// 交换区初始化
void swap_init(void);

// 分配一个空闲的swap slot，返回slot索引，失败返回-1
int alloc_swap_slot(void);

// 释放一个swap slot
void free_swap_slot(int slot_idx);

// 将页面内容写入交换区slot
void swap_write(int slot_idx, char *data);

// 从交换区slot读取页面内容
void swap_read(int slot_idx, char *data);

// 释放指定进程的所有swap slots
void free_proc_swap_slots(int pid);

// 设置slot的所有者信息
void swap_set_owner(int slot_idx, int pid, uint64 va);

// 获取当前时间（用于FIFO和LRU）
uint64 get_swap_time(void);

// 获取slot指针（用于调试）
struct SwapSlot* get_swap_slot(int slot_idx);

// 获取已使用的slot数量
int swap_used_count(void);

#endif
