#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "date.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "sleeplock.h" 
#include "proc.h"
#include "fs.h"     
#include "file.h"   
#include "fcntl.h"

uint64
sys_exit(void)
{
  int n;
  if(argint(0, &n) < 0)
    return -1;
  exit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return fork();
}

uint64
sys_wait(void)
{
  uint64 p;
  if(argaddr(0, &p) < 0)
    return -1;
  return wait(p);
}

uint64
sys_sbrk(void)
{
  int addr;
  int n;

  if(argint(0, &n) < 0)
    return -1;
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

uint64
sys_sleep(void)
{
  int n;
  uint ticks0;

  if(argint(0, &n) < 0)
    return -1;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(myproc()->killed){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  if(argint(0, &pid) < 0)
    return -1;
  return kill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}


/* Update for lab mmap */
uint64 sys_mmap(void) {
  uint64 addr;
  int length, prot, flags, fd;
  uint64 offset;
  struct proc *p = myproc();
  
  // 提取参数
  if(argaddr(0, &addr) < 0 || argint(1, &length) < 0 || 
     argint(2, &prot) < 0 || argint(3, &flags) < 0 ||
     argint(4, &fd) < 0 || argaddr(5, &offset) < 0) {
    return -1;
  }
  
  // 参数验证
  if(length <= 0 || length % PGSIZE != 0) {
    return -1;
  }
  
  if(fd < 0 || fd >= NOFILE) {
    return -1;
  }
  struct file *f = p->ofile[fd];
  if(!f) {
    return -1;
  }

  // MAP_PRIVATE 可以对只读文件写，但 MAP_SHARED 必须可写
  if((flags & MAP_SHARED) && (prot & PROT_WRITE) && !f->writable) {
    return -1;
  }
  
  // 找空闲的 VMA 槽位
  vma *v = 0;
  for(int i = 0; i < 16; i++) {
    if(!p->vmas[i].vaild) {
      v = &p->vmas[i];
      break;
    }
  }
  if(v == 0) {
    return -1;  
  }
  
  // 在进程地址空间中找到未使用的区域 
  uint64 mmap_addr = PGROUNDUP(p->sz);
  
  // 检查地址是否可用
  for(int i = 0; i < 16; i++) {
    if(p->vmas[i].vaild) {
      uint64 vma_end = p->vmas[i].start_addr + p->vmas[i].length;
      if(mmap_addr < vma_end) {
        mmap_addr = PGROUNDUP(vma_end);
      }
    }
  }
  
  // 初始化 VMA
  v->start_addr = mmap_addr;
  v->length = length;
  v->prot = prot;
  v->flags = flags;
  v->offset = offset;
  
  // 增加文件引用计数
  filedup(f);
  v->file = f;
  
  v->vaild = 1;
  
  // 更新进程的 mmap_base，为下一个映射做准备
  p->mmap_base = mmap_addr + length;
  
  // 返回映射的虚拟地址
  return mmap_addr;
}

uint64 sys_munmap(void) {
  uint64 addr;
  int length;
  struct proc *p = myproc();

  if(argaddr(0, &addr) < 0 || argint(1, &length) < 0)
    return -1;
  if(length % PGSIZE != 0) {
    return -1;  // 只支持页对齐的 length
  }

  vma *v = 0;

  for(int i = 0; i < 16; i++) {
    if(p->vmas[i].vaild && addr >= p->vmas[i].start_addr && 
       addr < p->vmas[i].start_addr + p->vmas[i].length) {
      v = &p->vmas[i];
      break;
    }
  }

  if(v == 0) return -1;

  // 处理脏页写回
  if(v->flags & MAP_SHARED) {
    for(uint64 curr = addr; curr < addr + length; curr += PGSIZE) {
      pte_t *pte = walk(p->pagetable, curr, 0);
      if(pte && (*pte & PTE_V)) {
        uint64 file_offset = v->offset + (curr - v->start_addr);
        uint64 pa = PTE2PA(*pte);
        
        begin_op();
        ilock(v->file->ip);
        writei(v->file->ip, 0, pa, file_offset, PGSIZE);  // 0 表示内核地址
        iunlock(v->file->ip);
        end_op();
      }
    }
  }

  
  for(uint64 curr = addr; curr < addr + length; curr += PGSIZE) {
    pte_t *pte = walk(p->pagetable, curr, 0);
    if(pte && (*pte & PTE_V)) {
      uint64 pa = PTE2PA(*pte);
      *pte = 0;
      kfree((void*)pa);
    }
  }

  // 更新 VMA
  if(addr == v->start_addr && length == v->length) {
    v->vaild = 0;
    fileclose(v->file);
  } else if(addr == v->start_addr) {
    v->start_addr += length;
    v->length -= length;
    v->offset += length;  
  } else {
    v->length -= length;
  }
  return 0;
}
