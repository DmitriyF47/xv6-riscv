#include "kernel/types.h"
#include "kernel/riscv.h"
#include "user/user.h"

#define ALIGN 16UL
#define ROUND_UP(n) (((n) + ALIGN - 1) & ~(ALIGN - 1))
#define NBINS 27
#define FREE_BLOCK (~0UL)

typedef struct arena Arena;
typedef struct block Block;
struct block {
  Arena *arena;
  uint64 size;       // Total bytes including this header.
  uint64 prev_size;  // Zero on the first block in an arena.
  uint64 requested;  // Payload bytes, or FREE_BLOCK.
};
struct arena {
  Arena *older;
  char *raw;         // Original break, possibly unaligned after external sbrk.
  uint64 bytes;
  Block *last;
};
struct links {
  Block *next;
  Block *prev;
};
#define MIN_BLOCK ROUND_UP(sizeof(Block) + sizeof(struct links))

static Block *bins[NBINS];
static Arena *newest;
static int tracing;

static Block *
first(Arena *a)
{
  return (Block *)((char *)a + ROUND_UP(sizeof(*a)));
}

static Block *
after(Block *b)
{
  return (Block *)((char *)b + b->size);
}

static struct links *
links(Block *b)
{
  return (struct links *)(b + 1);
}

// Upper bounds 64, 128, 256, ... bytes including the header.
static int
bin_for(uint64 size)
{
  int i = 0;
  for (uint64 bound = 64; size > bound && i < NBINS - 1; bound *= 2)
    i++;
  return i;
}

static void
insert(Block *b)
{
  int i = bin_for(b->size);
  links(b)->prev = 0;
  links(b)->next = bins[i];
  if (bins[i])
    links(bins[i])->prev = b;
  bins[i] = b;
}

static void
remove_free(Block *b)
{
  struct links *l = links(b);
  if (l->prev)
    links(l->prev)->next = l->next;
  else
    bins[bin_for(b->size)] = l->next;
  if (l->next)
    links(l->next)->prev = l->prev;
}

static Block *
take(uint64 need)
{
  for (int i = bin_for(need); i < NBINS; i++)
    for (Block *b = bins[i]; b; b = links(b)->next)
      if (b->size >= need) {
        remove_free(b);
        return b;
      }
  return 0;
}

static Block *
grow(uint64 need)
{
  char *raw = sbrk(0);
  uint64 start = ROUND_UP((uint64)raw);
  uint64 padding = start == (uint64)raw ? 0 : ALIGN;
  uint64 bytes = PGROUNDUP(need + ROUND_UP(sizeof(Arena)) + padding);
  if (bytes > 0x7fffffff || sbrk((int)bytes) == SBRK_ERROR)
    return 0;
  Arena *a = (Arena *)start;
  *a = (Arena){.older = newest, .raw = raw, .bytes = bytes};
  newest = a;
  Block *b = first(a);
  *b = (Block){.arena = a, .size = bytes - ROUND_UP(sizeof(*a)) - padding,
               .requested = FREE_BLOCK};
  a->last = b;
  return b;
}

static void
repair_next(Block *b, int was_last)
{
  if (was_last)
    b->arena->last = b;
  else
    after(b)->prev_size = b->size;
}

static void
merge_right(Block *left, Block *right)
{
  int was_last = right == left->arena->last;
  remove_free(right);
  left->size += right->size;
  repair_next(left, was_last);
}

// Return whole pages only. Never shrink across a caller's independent sbrk.
static void
trim(void)
{
  while (newest) {
    Arena *a = newest;
    Block *b = a->last;
    if (b->requested != FREE_BLOCK)
      break;
    int whole = b == first(a);
    uint64 bytes = whole ? a->bytes : PGROUNDDOWN(b->size - MIN_BLOCK);
    if (!bytes || a->raw + a->bytes != sbrk(0))
      break;
    Arena *older = a->older;
    remove_free(b);
    if (sbrk(-(int)bytes) == SBRK_ERROR) {
      insert(b);
      break;
    }
    if (whole) {
      newest = older;
    } else {
      a->bytes -= bytes;
      b->size -= bytes;
      insert(b);
      break;
    }
  }
}

void
mallocdebug(int enabled)
{
  tracing = enabled;
}

static void
dump(const char *operation)
{
  if (!tracing)
    return;
  uint64 used = 0, reserved = 0;
  fprintf(2, "[heap] %s brk=%p\n", operation, sbrk(0));
  for (Arena *a = newest; a; a = a->older) {
    reserved += a->bytes;
    for (Block *b = first(a); ; b = after(b)) {
      if (b->requested != FREE_BLOCK) {
        used += b->requested;
        fprintf(2, "  %p used size=%lu requested=%lu\n", b, b->size, b->requested);
      } else
        fprintf(2, "  %p free size=%lu bin=%d\n", b, b->size, bin_for(b->size));
      if (b == a->last)
        break;
    }
  }
  uint64 tenths = reserved ? 1000 * used / reserved : 0;
  fprintf(2, "  used/reserved=%lu/%lu bytes (%lu.%lu%%)\n",
          used, reserved, tenths / 10, tenths % 10);
}

void *
malloc(uint n)
{
  uint64 need = ROUND_UP(sizeof(Block) + (uint64)n);
  if (need < MIN_BLOCK)
    need = MIN_BLOCK;
  Block *b = take(need);
  if (!b && !(b = grow(need)))
    return 0;
  if (b->size - need >= MIN_BLOCK) {
    int was_last = b == b->arena->last;
    uint64 remainder = b->size - need;
    b->size = need;
    Block *r = after(b);
    *r = (Block){.arena = b->arena, .size = remainder, .prev_size = need,
                 .requested = FREE_BLOCK};
    repair_next(r, was_last);
    insert(r);
  }
  b->requested = n;
  dump("malloc");
  return b + 1;
}

void
free(void *p)
{
  if (!p)
    return;
  Block *b = (Block *)p - 1;
  b->requested = FREE_BLOCK;
  if (b != b->arena->last && after(b)->requested == FREE_BLOCK)
    merge_right(b, after(b));
  if (b->prev_size) {
    Block *prev = (Block *)((char *)b - b->prev_size);
    if (prev->requested == FREE_BLOCK) {
      remove_free(prev);
      int was_last = b == b->arena->last;
      prev->size += b->size;
      repair_next(prev, was_last);
      b = prev;
    }
  }
  insert(b);
  trim();
  dump("free");
}
