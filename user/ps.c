#include "kernel/types.h"
#include "user/user.h"

static const char *states[] = {
  [SLEEPING] = "SLEEPING", [RUNNABLE] = "RUNNABLE",
  [RUNNING] = "RUNNING",   [ZOMBIE] = "ZOMBIE",
};

// xv6 printf has no field-width support.
static void
column(const char *s, int width)
{
  printf("%s", s);
  for (int i = strlen(s); i < width; i++)
    printf(" ");
}

int
main(void)
{
  int lim = 2;
  for (;;) {
    if ((uint)lim > 0x7fffffffU / sizeof(struct procinfo)) {
      fprintf(2, "ps: process list too large\n");
      exit(1);
    }
    struct procinfo *list = malloc(lim * sizeof(*list));
    if (list == 0) {
      fprintf(2, "ps: out of memory\n");
      exit(1);
    }
    int n = ps_listinfo(list, lim);
    if (n < 0) {
      free(list);
      fprintf(2, "ps: ps_listinfo failed\n");
      exit(1);
    }
    if (n <= lim) {
      printf("PID\t");
      column("NAME", PROC_NAME_LEN + 1);
      column("STATE", 10);
      printf("PPID\n");
      for (int i = 0; i < n; i++) {
        printf("%d\t", list[i].pid);
        column(list[i].name, PROC_NAME_LEN + 1);
        column(states[list[i].state], 10);
        printf("%d\n", list[i].ppid);
      }
      free(list);
      exit(0);
    }
    free(list);
    lim = n;
  }
}
