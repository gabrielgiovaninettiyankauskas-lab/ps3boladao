#ifndef BOLADAO_PKGI_H
#define BOLADAO_PKGI_H
#include <stdint.h>
#include "library.h"

#define PKGI_LIMIT 8192
typedef struct {
    char id[10], name[100], url[LIBRARY_URL], sha256[65], region[4], key[100], local_id[20];
    uint64_t bytes;
} PkgiGame;

unsigned pkgi_read(const char *directory, PkgiGame games[PKGI_LIMIT], bool *truncated);
#endif
