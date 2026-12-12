#ifndef XV6_PROCINFO_H
#define XV6_PROCINFO_H

enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

#define PROC_NAME_LEN 16

struct procinfo {
  int pid;
  char name[PROC_NAME_LEN];
  enum procstate state;
  int ppid; // Zero if there is no parent.
};

#endif
