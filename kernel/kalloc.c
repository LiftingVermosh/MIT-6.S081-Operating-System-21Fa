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

// Reference counts for each physical pages
uint32 ref_counts [PHYSTOP/PGSIZE];
struct spinlock ref_lock; 

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

void init_ref_counts(){
  for(int i = 0; i < PHYSTOP/PGSIZE; i++) {
    ref_counts[i] = 0;
  }
}

void increase_ref_counts(uint64 pa) {
  acquire(&ref_lock);
  // uint64 idx = (uint64)pa/PGSIZE;
  // printf("INC: pa %p, ref %d\n", pa, ref_counts[idx]); 
  ref_counts[pa/PGSIZE]++;
  release(&ref_lock); 
}

// void decrease_ref_counts(uint64 pa) {
//   acquire(&ref_lock); 
//   uint64 idx = (uint64)pa/PGSIZE;
//   printf("DEC: pa %p, ref %d\n", pa, ref_counts[idx]);
//   ref_counts[pa/PGSIZE]--;
//   release(&ref_lock); 
// }

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&ref_lock, "ref_counts");
  // Initialize reference counts 
  init_ref_counts();

  void *freemem_start = (void*)PGROUNDUP((uint64)&ref_counts[PHYSTOP/PGSIZE - 1] + sizeof(uint32));
  // Debugging print to verify the start of free memory
  printf("Freelist starts at: %p\n", freemem_start);

  freerange(freemem_start, (void*)PHYSTOP);

}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  acquire(&kmem.lock); // 保护 kmem.freelist
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE){
    struct run *r = (struct run*)p;
    r->next = kmem.freelist;
    kmem.freelist = r;
    acquire(&ref_lock);
    ref_counts[(uint64)p / PGSIZE] = 1;
    release(&ref_lock);
  }
  release(&kmem.lock);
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
    panic("kfree: invalid pa or address out of bounds");
  
  acquire(&ref_lock);
  uint64 idx = (uint64)pa / PGSIZE;
  
  if (ref_counts[idx] == 0) {
    release(&ref_lock);
    panic("kfree: freeing page with 0 ref_count!");
  }
  
  ref_counts[idx]--;
  
  if (ref_counts[idx] > 0) {
    release(&ref_lock);
    return;
  }
  
  release(&ref_lock);
  
  memset(pa, 1, PGSIZE);
  
  r = (struct run*)pa;
  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
  
  // 重新进入空闲列表后恢复为 1
  acquire(&ref_lock);
  ref_counts[(uint64)pa / PGSIZE] = 1;
  release(&ref_lock);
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
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);
  if(r) {    
    memset((char*)r, 5, PGSIZE);
  }
  return (void*)r;
}