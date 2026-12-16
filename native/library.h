#ifndef BOLADAO_LIBRARY_H
#define BOLADAO_LIBRARY_H

#include "transfer.h"

#define LIBRARY_LIMIT 512
#define LIBRARY_BYTES (512 * 1024)
#define LIBRARY_URL 384

typedef struct {
    char id[48], title[10], name[100], url[LIBRARY_URL], region[8], sha256[65];
    uint64_t size;
} LibraryItem;

typedef struct {
    char name[48];
    unsigned count;
    LibraryItem items[LIBRARY_LIMIT];
} Library;

bool library_https(const char *url);
bool library_read(const char *path, Library *result);
#endif
