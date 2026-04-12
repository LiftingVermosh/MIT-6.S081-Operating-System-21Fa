// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

extern uint ticks;

#define BUCKETS_LIMIT 13
#define HASH(blockno) (blockno % BUCKETS_LIMIT)

struct {
  struct spinlock replacelock;       // 替换时的全局锁
  struct spinlock locks[BUCKETS_LIMIT];
  struct buf buckets[BUCKETS_LIMIT]; // 每个桶是一个链表头
  struct buf buf[NBUF];              // 物理缓冲区池
} bcache;

void binit(void) {
  // 初始化桶锁和桶链表头
  for(int i = 0; i < BUCKETS_LIMIT; i++) {
    char bucket_name[20];
    // Init lock
    snprintf(bucket_name, sizeof(bucket_name), "bcache_bucket_%d", i);
    initlock(&bcache.locks[i], bucket_name);

    bcache.buckets[i].next = &bcache.buckets[i]; // 哨兵节点
    bcache.buckets[i].prev = &bcache.buckets[i];
  }
  // 将所有预分配的 buf 挂载到某个桶里
  for(int i = 0; i < NBUF; i++) {
    struct buf *b = &bcache.buf[i];
    initsleeplock(&b->lock, "buffer");
    // 插入到 buckets[0] 链表中
    b->next = bcache.buckets[0].next;
    b->prev = &bcache.buckets[0];
    bcache.buckets[0].next->prev = b;
    bcache.buckets[0].next = b;
  }
  initlock(&bcache.replacelock, "bcache_repl"); 
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  int bid = HASH(blockno);
  struct buf *b;

  acquire(&bcache.locks[bid]);
  for(b = bcache.buckets[bid].next; b != &bcache.buckets[bid]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.locks[bid]);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.locks[bid]);

  acquire(&bcache.replacelock);
  acquire(&bcache.locks[bid]);
  for(b = bcache.buckets[bid].next; b != &bcache.buckets[bid]; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.locks[bid]);
      release(&bcache.replacelock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.locks[bid]);

  // 获取所有桶锁进行搜索
  struct buf *victim = 0;
  uint min_ticks = 0xffffffff;
  int victim_bid = -1;

  for(int i = 0; i < BUCKETS_LIMIT; i++) {
    acquire(&bcache.locks[i]);
    for(struct buf *tmp = bcache.buckets[i].next; tmp != &bcache.buckets[i]; tmp = tmp->next) {
      if(tmp->refcnt == 0 && tmp->timestamp < min_ticks) {
        min_ticks = tmp->timestamp;
        victim = tmp;
        victim_bid = i;
      }
    }
  }

  if(victim) {
    if(victim_bid != bid) {
      victim->next->prev = victim->prev;
      victim->prev->next = victim->next;
      victim->next = bcache.buckets[bid].next;
      victim->prev = &bcache.buckets[bid];
      bcache.buckets[bid].next->prev = victim;
      bcache.buckets[bid].next = victim;
    }
    
    victim->dev = dev;
    victim->blockno = blockno;
    victim->valid = 0;
    victim->refcnt = 1;
    victim->timestamp = 0;
  }

  for(int i = 0; i < BUCKETS_LIMIT; i++) {
    release(&bcache.locks[i]);
  }

  release(&bcache.replacelock);

  if(victim) {
    acquiresleep(&victim->lock);
    return victim;
  }

  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int bucket_id = HASH(b->blockno);

  acquire(&bcache.locks[bucket_id]);
  b->refcnt--;
  if (b->refcnt == 0) {
    // no one is waiting for it.
    b->timestamp = ticks; // 记录释放时间
  }
  
  release(&bcache.locks[bucket_id]);
}

void
bpin(struct buf *b) {
  int bucket_id = HASH(b->blockno);
  acquire(&bcache.locks[bucket_id]);
  b->refcnt++;
  release(&bcache.locks[bucket_id]);
}

void
bunpin(struct buf *b) {
  int bucket_id = HASH(b->blockno);
  acquire(&bcache.locks[bucket_id]);
  b->refcnt--;
  release(&bcache.locks[bucket_id]);
}


