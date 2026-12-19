#ifndef BOLADAO_RESUME_PREFIX_H
#define BOLADAO_RESUME_PREFIX_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
/* Compare the previously saved prefix byte for byte before appending any
   new data. No trust in URL alone, no destructive "retry from zero". */
static inline bool prefix_consume(FILE *saved, uint64_t *remaining,
                                  char *incoming, uint32_t *count)
{
    unsigned char expected[4096];
    uint32_t consumed = 0;
    while (*remaining && consumed < *count) {
        size_t n = *count - consumed;
        if (n > sizeof expected) n = sizeof expected;
        if ((uint64_t)n > *remaining) n = (size_t)*remaining;
        if (fread(expected,1,n,saved) != n || memcmp(expected,incoming+consumed,n))
            return false;
        consumed += (uint32_t)n;
        *remaining -= n;
    }
    if (consumed) {
        *count -= consumed;
        memmove(incoming,incoming+consumed,*count);
    }
    return true;
}
#endif
