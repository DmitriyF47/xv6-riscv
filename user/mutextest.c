#include "kernel/types.h"
#include "user/user.h"

static void
fail(const char *operation)
{
  fprintf(2, "mutextest: %s failed\n", operation);
  exit(1);
}

static void
lines(int argc, char **argv, int fd)
{
  int pid = getpid();
  for (int i = 1; i < argc; i++) {
    for (char *c = argv[i]; *c; c++) {
      if (fd >= 0 && mutex_lock(fd) < 0)
        fail("mutex_lock");
      printf("%d: arg %d, ", pid, i);
      pause(1); // Give the other process a chance to print mid-line.
      printf("char '%c'\n", *c);
      if (fd >= 0 && mutex_unlock(fd) < 0)
        fail("mutex_unlock");
    }
  }
}

int
main(int argc, char **argv)
{
  int done[2], status;
  char byte;
  if (argc < 2) {
    fprintf(2, "usage: mutextest arg ...\n");
    exit(1);
  }
  int fd = mutex();
  if (fd < 0 || pipe(done) < 0 || mutex_lock(fd) < 0)
    fail("setup");
  printf("Without mutex\n");
  int child = fork();
  if (child < 0)
    fail("fork");
  if (child == 0) {
    close(done[0]);
    lines(argc, argv, -1);
    if (write(done[1], "x", 1) != 1)
      fail("signal");
    close(done[1]);
    // Parent holds fd until both finish the first phase.
    lines(argc, argv, fd);
    exit(0);
  }
  close(done[1]);
  lines(argc, argv, -1);
  if (read(done[0], &byte, 1) != 1)
    fail("barrier");
  close(done[0]);
  printf("With mutex\n");
  if (mutex_unlock(fd) < 0)
    fail("mutex_unlock");
  lines(argc, argv, fd);
  if (wait(&status) != child || status != 0 || close(fd) < 0)
    fail("cleanup");
  exit(0);
}
