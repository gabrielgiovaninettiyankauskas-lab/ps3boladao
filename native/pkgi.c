#include "pkgi.h"
#include "pkg_layout.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>

enum { MAX_FIELDS = 32, ROW_BYTES = 4096, MAX_DATABASE = 24 * 1024 * 1024 };
enum { ID, TYPE, NAME, LICENSE, URL, SIZE, CHECKSUM, FIELD_COUNT };
static const char *const tags[FIELD_COUNT] = {"contentid", "type", "name", "rap", "url", "size", "checksum"};

static unsigned columns(char *line, int delimiter, char *fields[MAX_FIELDS])
{
    line[strcspn(line, "\r\n")] = 0;
    unsigned count = 0;
    for (;;) {
        if (count == MAX_FIELDS) return 0;
        char *read = line, *write = line;
        fields[count++] = write;
        if (*read == '"' && delimiter == ',') {
            ++read;
            while (*read) {
                if (*read == '"') {
                    if (read[1] != '"') break;
                    ++read;
                }
                *write++ = *read++;
            }
            if (*read != '"') return 0;
            ++read;
        } else {
            read += strcspn(read, (char[]){(char)delimiter, 0});
            write = read;
        }
        if (*read && *read != delimiter) return 0;
        const bool more = *read != 0;
        *write = 0;
        if (!more) return count;
        line = read + 1;
    }
}

static bool format(const char *directory, int *separator, int map[FIELD_COUNT])
{
    char path[256], line[512], definition[512];
    snprintf(path, sizeof path, "%s/dbformat.txt", directory);
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (errno != ENOENT) return false;
        const int defaults[FIELD_COUNT] = {0, 1, 2, 4, 5, 6, 7};
        memcpy(map, defaults, sizeof defaults);
        *separator = ',';
        return true;
    }
    bool read = fgets(line, sizeof line, f) && fgets(definition, sizeof definition, f);
    fclose(f);
    if (!read || (line[0] != '\t' && !ispunct((unsigned char)line[0])) ||
        (line[1] != '\r' && line[1] != '\n')) return false;
    *separator = line[0];
    char *fields[MAX_FIELDS];
    const unsigned count = columns(definition, *separator, fields);
    for (unsigned i = 0; i < FIELD_COUNT; ++i) {
        map[i] = -1;
        for (unsigned j = 0; j < count; ++j)
            if (!strcasecmp(fields[j], tags[i])) { map[i] = (int)j; break; }
    }
    return map[ID] >= 0 && map[NAME] >= 0;
}

static const char *field(char **fields, unsigned count, int index)
{
    return index >= 0 && (unsigned)index < count ? fields[index] : "";
}

static bool game_row(char **columns_, unsigned count, const int map[FIELD_COUNT],
                     bool game_file, PkgiGame *game)
{
    const char *type = field(columns_, count, map[TYPE]);
    if (*type ? (strcmp(type, "1") && strcasecmp(type, "game") && !(game_file && !strcmp(type, "0")))
              : !game_file) return false;
    const char *id = field(columns_, count, map[ID]);
    const char *name = field(columns_, count, map[NAME]);
    if (strlen(id) != 36 || id[6] != '-' || id[16] != '_' ||
        strspn(id + 7, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 || !*name) return false;
    *game = (PkgiGame){0};
    memcpy(game->id, id + 7, 9);
    if (!strcmp(game->id, "BOLD00001")) return false;
    snprintf(game->name, sizeof game->name, "%.99s", name);
    snprintf(game->region, sizeof game->region, "%s",
             !strncmp(id, "UP", 2) ? "USA" : !strncmp(id, "EP", 2) ? "EUR" :
             !strncmp(id, "JP", 2) ? "JPN" : "ALL");
    for (unsigned i = 0; i < 9; ++i) game->local_id[i + 5] = (char)tolower((unsigned char)game->id[i]);
    memcpy(game->local_id, "pkgi-", 5);
    const char *url = field(columns_, count, map[URL]);
    /* Keep discovery available for every entry. Only direct HTTPS packages
       explicitly marked with an empty license field can enter the app's queue. */
    if (map[LICENSE] >= 0 && (unsigned)map[LICENSE] < count &&
        !*field(columns_, count, map[LICENSE]) && library_https(url)) {
        strcpy(game->url, url);
        const char *size = field(columns_, count, map[SIZE]);
        if (*size && strspn(size, "0123456789") == strlen(size)) {
            errno = 0;
            uint64_t value = strtoull(size, NULL, 10);
            if (!errno && value >= 128 && value <= PKG_SIZE_LIMIT) game->bytes = value;
        }
        const char *digest = field(columns_, count, map[CHECKSUM]);
        if (strlen(digest) == 64 && strspn(digest, "0123456789abcdef") == 64)
            strcpy(game->sha256, digest);
    }
    size_t length = strlen(game->name);
    const char *suffixes[] = {" (USA)", " (EUR)", " (EUROPE)", " (US)", " (JPN)", " (JAPAN)",
                              " [USA]", " [EUR]", " [JPN]", " (BRAZIL)"};
    for (unsigned i = 0; i < sizeof suffixes / sizeof *suffixes; ++i) {
        size_t n = strlen(suffixes[i]);
        if (length > n && !strcasecmp(game->name + length - n, suffixes[i])) { length -= n; break; }
    }
    size_t used = 0;
    bool gap = false;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char c = (unsigned char)game->name[i];
        if (isspace(c)) { gap = used != 0; continue; }
        if (gap) game->key[used++] = ' ';
        gap = false;
        game->key[used++] = (char)tolower(c);
    }
    return used != 0;
}

static int preference(const PkgiGame *a, const PkgiGame *b)
{
    if (!!*a->url != !!*b->url) return *a->url ? -1 : 1;
    if (!!*a->sha256 != !!*b->sha256) return *a->sha256 ? -1 : 1;
    if (!strcmp(a->region, "USA") != !strcmp(b->region, "USA"))
        return !strcmp(a->region, "USA") ? -1 : 1;
    const int id = strcmp(a->id, b->id);
    if (id) return id;
    const int name = strcmp(a->name, b->name);
    return name ? name : strcmp(a->url, b->url);
}

static int by_id(const void *left, const void *right)
{
    const PkgiGame *a = left, *b = right;
    const int order = strcmp(a->id, b->id);
    return order ? order : preference(a, b);
}

static int by_name(const void *left, const void *right)
{
    const PkgiGame *a = left, *b = right;
    const int order = strcmp(a->key, b->key);
    return order ? order : preference(a, b);
}

unsigned pkgi_read(const char *directory, PkgiGame games[PKGI_LIMIT], bool *truncated)
{
    int separator, map[FIELD_COUNT];
    *truncated = false;
    if (!format(directory, &separator, map)) return 0;
    unsigned total = 0;
    for (unsigned source = 0; source < 2; ++source) {
        char path[256], line[ROW_BYTES];
        snprintf(path, sizeof path, "%s/%s", directory, source ? "pkgi.txt" : "pkgi_games.txt");
        FILE *file = fopen(path, "rb");
        if (!file) continue;
        size_t bytes = 0;
        while (fgets(line, sizeof line, file)) {
            const size_t n = strlen(line);
            bytes += n;
            if (bytes > MAX_DATABASE || total == PKGI_LIMIT) { *truncated = true; break; }
            if (!n || (line[n - 1] != '\n' && !feof(file))) {
                int c;
                while (bytes < MAX_DATABASE && (c = fgetc(file)) != EOF && c != '\n') ++bytes;
                if (bytes >= MAX_DATABASE) { *truncated = true; break; }
                continue;
            }
            char *fields[MAX_FIELDS];
            const unsigned count = columns(line, separator, fields);
            if (count && game_row(fields, count, map, source == 0, &games[total])) ++total;
        }
        fclose(file);
    }
    qsort(games, total, sizeof *games, by_id);
    unsigned kept = 0;
    for (unsigned i = 0; i < total; ++i)
        if (!i || strcmp(games[i - 1].id, games[i].id)) games[kept++] = games[i];
    qsort(games, kept, sizeof *games, by_name);
    total = 0;
    for (unsigned i = 0; i < kept; ++i)
        if (!i || strcmp(games[i - 1].key, games[i].key)) games[total++] = games[i];
    return total;
}
