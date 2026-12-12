#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"

#define CHECK(c) do { if (!(c)) { \
  fprintf(2, "heaptest: line %d: %s\n", __LINE__, #c); exit(1); \
} } while (0)

struct node {
  struct node *next;
  int value;
};

static void
list_test(void)
{
  struct node *head = 0;
  for (int i = 0; i < 4; i++) {
    struct node *n = malloc(sizeof(*n));
    CHECK(n && (uint64)n % 16 == 0);
    n->value = i;
    n->next = head;
    head = n;
  }
  struct node *hole = head->next;
  head->next = hole->next;
  free(hole);
  struct node *replacement = malloc(sizeof(*replacement));
  CHECK(replacement == hole);
  replacement->value = 2;
  replacement->next = head->next;
  head->next = replacement;
  for (int i = 3; i >= 0; i--) {
    CHECK(head && head->value == i);
    struct node *next = head->next;
    free(head);
    head = next;
  }
  CHECK(head == 0);
}

int
main(void)
{
  char *base = sbrk(0);
  mallocdebug(1);
  list_test();
  CHECK(sbrk(0) == base);
  mallocdebug(0);

  // Fill a page so only the joined holes can satisfy the next request.
  char *a = malloc(800), *b = malloc(800), *c = malloc(800);
  char *guard = malloc(1450);
  CHECK(a && b && c && guard);
  char *limit = sbrk(0);
  free(a);
  free(c);
  free(b);
  char *joined = malloc(2300);
  CHECK(joined == a && sbrk(0) == limit);
  free(guard);
  free(joined);
  CHECK(sbrk(0) == base);
  void *empty = malloc(0);
  CHECK(empty);
  free(empty);
  CHECK(sbrk(0) == base);

  char *large = malloc(4 * PGSIZE);
  char *pin = malloc(2 * PGSIZE);
  CHECK(large && pin);
  large[4 * PGSIZE - 1] = 12;
  pin[2 * PGSIZE - 1] = 34;
  CHECK(large[4 * PGSIZE - 1] == 12);
  free(large);
  // Use the older arena. Dropping the newer one can now trim both.
  char *live = malloc(PGSIZE);
  CHECK(live == large && pin[2 * PGSIZE - 1] == 34);
  live[PGSIZE - 1] = 56;
  free(pin);
  CHECK(sbrk(0) == base + 2 * PGSIZE && live[PGSIZE - 1] == 56);
  free(live);
  CHECK(sbrk(0) == base);
  CHECK(malloc(0xffffffffU) == 0);
  free(0);
  CHECK(sbrk(0) == base);
  printf("heaptest: PASS\n");
  exit(0);
}
