#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "proc.h"
#include "fs.h"
#include "file.h"

int
mutexalloc(struct file **f)
{
  struct sleeplock *m;

  if ((*f = filealloc()) == 0)
    return -1;

  if ((m = (struct sleeplock *)kalloc()) == 0) {
    fileclose(*f);
    return -1;
  }

  if (MUTEX_DEBUG)
    printk("[mutex] pid=%d addr=%p kalloc\n",
           myproc()->pid, (void *)m);

  initsleeplock(m, "mutex");

  (*f)->type = FD_MUTEX;
  (*f)->readable = 0;
  (*f)->writable = 0;
  (*f)->mutex = m;

  if (MUTEX_DEBUG)
    printk("[mutex] pid=%d addr=%p mutexalloc\n",
           myproc()->pid, (void *)m);

  return 0;
}

void
mutexclose(struct sleeplock *m)
{
  if (MUTEX_DEBUG) {
    printk("[mutex] pid=%d addr=%p mutexclose\n",
           myproc()->pid, (void *)m);

    printk("[mutex] pid=%d addr=%p kfree\n",
           myproc()->pid, (void *)m);
  }

  kfree((void *)m);
}

int
mutexlock(struct sleeplock *m)
{
  if (holdingsleep(m))
    return -1;
  acquiresleep(m);
  if (MUTEX_DEBUG)
    printk("[mutex] pid=%d addr=%p mutex_lock\n", myproc()->pid, (void *)m);
  return 0;
}

int
mutexunlock(struct sleeplock *m)
{
  if (!holdingsleep(m))
    return -1;
  if (MUTEX_DEBUG)
    printk("[mutex] pid=%d addr=%p mutex_unlock\n", myproc()->pid, (void *)m);
  releasesleep(m);
  return 0;
}
