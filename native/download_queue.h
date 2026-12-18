#ifndef BOLADAO_DOWNLOAD_QUEUE_H
#define BOLADAO_DOWNLOAD_QUEUE_H
#include <stdbool.h>
#include <string.h>

/* A pending list contains each title once. The active worker is never moved
   until its terminal snapshot is published; commit then preserves its partial. */
static inline int queue_find(const unsigned *items, unsigned count, unsigned game)
{
    for (unsigned i = 0; i < count; ++i) if (items[i] == game) return (int)i;
    return -1;
}
static inline unsigned queue_remove(unsigned *items, unsigned *count, unsigned position)
{
    unsigned game = items[position];
    --*count;
    memmove(items + position, items + position + 1, (*count - position) * sizeof *items);
    return game;
}
static inline bool queue_prioritize(unsigned *items, unsigned *count, unsigned capacity,
                                    unsigned game)
{
    int position = queue_find(items, *count, game);
    if (position < 0 && *count >= capacity) return false;
    if (position >= 0) queue_remove(items, count, (unsigned)position);
    memmove(items + 1, items, *count * sizeof *items);
    items[0] = game;
    ++*count;
    return true;
}
static inline bool queue_commit_switch(unsigned *items, unsigned *count, unsigned capacity,
                                       int *active, unsigned target, bool keep_previous)
{
    int position = queue_find(items, *count, target);
    if (position < 0 || *active == (int)target) return false;
    if (keep_previous && *active >= 0 && *count > capacity) return false;
    queue_remove(items, count, (unsigned)position);
    if (keep_previous && *active >= 0 && queue_find(items, *count, (unsigned)*active) < 0)
        items[(*count)++] = (unsigned)*active;
    *active = (int)target;
    return true;
}
#endif
