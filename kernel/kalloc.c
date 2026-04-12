// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"



void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

/* Update for lab lock */
typedef struct {
  struct spinlock lock;
  struct run *freelist;
} kmem_unit;

kmem_unit cpus_kmem[NCPU];

void kinit() {
  for(int i = 0; i < NCPU; ++i){
    char cur_lock_name[10];
    snprintf(cur_lock_name, sizeof(cur_lock_name), "kmem_%d", i);

    initlock(&cpus_kmem[i].lock, cur_lock_name);
  }

  freerange(end, (void*)PHYSTOP); 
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

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  // 获取当前 cpu
  push_off();
  int cur_cpu = cpuid();
  pop_off();

  acquire(&cpus_kmem[cur_cpu].lock);
  r->next = cpus_kmem[cur_cpu].freelist;
  cpus_kmem[cur_cpu].freelist = r;
  release(&cpus_kmem[cur_cpu].lock);

}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  // 获取当前 cpu
  push_off();
  int cur_cpu = cpuid();
  pop_off();
  
  acquire(&cpus_kmem[cur_cpu].lock);
  r = cpus_kmem[cur_cpu].freelist;
  if(r) {
    cpus_kmem[cur_cpu].freelist = r->next;
  }
  release(&cpus_kmem[cur_cpu].lock);
  
  if(!r) {
    for(int i = 0; i < NCPU; i++) {
      if(i == cur_cpu) continue;
      acquire(&cpus_kmem[i].lock);
      r = cpus_kmem[i].freelist;
      if(r) {
        cpus_kmem[i].freelist = r->next;
        release(&cpus_kmem[i].lock);
        break; // 窃取到一个页面就退出
      }
      release(&cpus_kmem[i].lock);
    }
  }

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
