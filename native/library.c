#include "library.h"
#include "pkg_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

bool library_https(const char *url)
{
    if (strncmp(url, "https://", 8) || strlen(url) >= LIBRARY_URL) return false;
    const char *host = url + 8, *path = strchr(host, '/');
    if (!path || path == host || !path[1] || host[0] == '.' || path[-1] == '.') return false;
    for (const char *p = host; p < path; ++p)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '-') return false;
    for (const char *p = path; *p; ++p)
        if ((unsigned char)*p <= 32 || (unsigned char)*p >= 127 ||
            *p == '#' || *p == '\\') return false;
    return true;
}

static bool safe_id(const char *s)
{
    if (!*s || strlen(s) > 42) return false;
    for (; *s; ++s)
        if (!(*s >= 'a' && *s <= 'z') && !(*s >= '0' && *s <= '9') && *s != '-') return false;
    return true;
}

bool library_read(const char *path, Library *result)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    char line[640];
    size_t used = 0;
    bool ok = false, first = true;
    result->count = 0;
    while (fgets(line, sizeof line, file)) {
        size_t len = strlen(line);
        used += len;
        if (!len || line[len - 1] != '\n' || used > LIBRARY_BYTES) goto done;
        line[--len] = 0;
        if (len && line[len - 1] == '\r') line[--len] = 0;
        for (size_t i = 0; i < len; ++i)
            if ((unsigned char)line[i] < 32 && line[i] != '\t') goto done;
        if (first) {
            first = false;
            if (strncmp(line, "BOLADAO1\t", 9) || !line[9] ||
                strchr(line + 9, '\t') || strlen(line + 9) >= sizeof result->name) goto done;
            memcpy(result->name, line + 9, strlen(line + 9) + 1);
            continue;
        }
        if (result->count == LIBRARY_LIMIT) goto done;
        char *fields[6] = {line};
        for (unsigned i = 1; i < 6; ++i) {
            char *split = strchr(fields[i - 1], '\t');
            if (!split) goto done;
            *split = 0;
            fields[i] = split + 1;
        }
        if (strchr(fields[5], '\t') || !safe_id(fields[0]) || strlen(fields[1]) != 9 ||
            strspn(fields[1], "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 ||
            !*fields[2] || strlen(fields[2]) >= sizeof result->items[0].name ||
            !library_https(fields[3]) || !*fields[4] ||
            strspn(fields[4], "0123456789") != strlen(fields[4]) ||
            (strcmp(fields[5], "ALL") && strcmp(fields[5], "USA") &&
             strcmp(fields[5], "EUR") && strcmp(fields[5], "JPN"))) goto done;
        errno = 0;
        uint64_t size = strtoull(fields[4], NULL, 10);
        if (errno || size > PKG_SIZE_LIMIT || (size && size < 128)) goto done;
        for (unsigned i = 0; i < result->count; ++i)
            if (!strcmp(fields[0], result->items[i].id) ||
                !strcmp(fields[1], result->items[i].title)) goto done;
        LibraryItem *item = &result->items[result->count++];
        strcpy(item->id, fields[0]);
        strcpy(item->title, fields[1]);
        strcpy(item->name, fields[2]);
        strcpy(item->url, fields[3]);
        strcpy(item->region, fields[5]);
        item->size = size;
    }
    ok = result->count && !ferror(file);
done:
    fclose(file);
    return ok;
}
