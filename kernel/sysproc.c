#include "types.h"
#include "riscv.h"
#include "param.h"
#include "defs.h"
#include "date.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"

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


#ifdef LAB_PGTBL
int sys_pgaccess(void) {
  uint64 target_addr, output_addr;
  int num_pages;
  const int SCAN_LIMIT = 64;
  struct proc *p = myproc();
  uint64 bitmask = 0;      

  // 解析参数
  if(argaddr(0, &target_addr) < 0 || argint(1, &num_pages) < 0 || argaddr(2, &output_addr) < 0)
    return -1;

  // 限制扫描页数 
  if(num_pages > SCAN_LIMIT) num_pages = SCAN_LIMIT;

  for(int i = 0; i < num_pages; i++) {
    // 使用 walk 查找页表项指针
    pte_t *pte = walk(p->pagetable, target_addr + i * PGSIZE, 0);
    
    // 检查 PTE 是否有效且 PTE_A 位是否被硬件标记 
    if(pte != 0 && (*pte & PTE_V) && (*pte & PTE_A)) {
      // 如果已访问，在位掩码的对应位置 1 
      bitmask |= (1L << i);
      
      // 检查后清除 PTE_A 位
      *pte &= ~PTE_A;
    }
  }

  // 将构建好的位掩码拷贝回用户空间
  if(copyout(p->pagetable, output_addr, (char *)&bitmask, sizeof(bitmask)) < 0)
    return -1;
  return 0;
}
#endif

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

/* Update for lab 4 Page table */