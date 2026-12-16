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

bool library_psn_host(const char *host, size_t length)
{
    static const char *const names[] = {
        "zeus.dl.playstation.net", "ares.dl.playstation.net"
    };
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; ++i)
        if (length == strlen(names[i]) && !strncmp(host, names[i], length)) return true;
    return false;
}

bool library_psn_http(const char *url)
{
    if (strncmp(url, "http://", 7)) return false;
    const char *path = strchr(url + 7, '/');
    if (!path || !library_psn_host(url + 7, (size_t)(path - url - 7)) ||
        strncmp(path, "/cdn/", 5) || !path[5] || strlen(url) >= LIBRARY_URL)
        return false;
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

static bool add_item(Library *result, const char *const fields[7])
{
    if (!safe_id(fields[0]) || strlen(fields[1]) != 9 ||
        strspn(fields[1], "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != 9 ||
        !strcmp(fields[1], "BOLD00001") || !*fields[2] ||
        strlen(fields[2]) >= sizeof result->items[0].name ||
        !library_https(fields[3]) || !*fields[4] ||
        strspn(fields[4], "0123456789") != strlen(fields[4]) ||
        (strcmp(fields[5], "ALL") && strcmp(fields[5], "USA") &&
         strcmp(fields[5], "EUR") && strcmp(fields[5], "JPN")) ||
        (*fields[6] && (strlen(fields[6]) != 64 ||
         strspn(fields[6], "0123456789abcdef") != 64))) return false;
    errno = 0;
    uint64_t size = strtoull(fields[4], NULL, 10);
    if (errno || size > PKG_SIZE_LIMIT || (size && size < 128)) return false;
    for (unsigned i = 0; i < result->count; ++i) {
        if (!strcmp(fields[1], result->items[i].title)) return true;
        if (!strcmp(fields[0], result->items[i].id)) return false;
    }
    /* Fonte maior que o teto: mantem os primeiros LIBRARY_LIMIT titulos
       em vez de descartar a biblioteca inteira. */
    if (result->count == LIBRARY_LIMIT) return true;
    LibraryItem *item = &result->items[result->count++];
    strcpy(item->id, fields[0]);
    strcpy(item->title, fields[1]);
    strcpy(item->name, fields[2]);
    strcpy(item->url, fields[3]);
    strcpy(item->region, fields[5]);
    strcpy(item->sha256, fields[6]);
    item->size = size;
    return true;
}

static unsigned split_row(char *line, char separator, const char *fields[7])
{
    unsigned count = 0;
    for (;;) {
        if (count == 7) return 0;
        fields[count++] = line;
        if (separator == ',' && *line == '"') {
            char *read = line + 1, *write = line;
            while (*read) {
                if (*read == '"') {
                    if (read[1] != '"') break;
                    ++read;
                }
                *write++ = *read++;
            }
            if (*read != '"' || (read[1] && read[1] != separator)) return 0;
            const bool more = read[1] == separator;
            *write = 0;
            if (!more) return count;
            line = read + 2;
        } else {
            char *end = strchr(line, separator);
            if (!end) return count;
            *end = 0;
            line = end + 1;
        }
    }
}

static bool read_rows(FILE *file, Library *result)
{
    char line[768], separator = '\t';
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
            if (strncmp(line, "BOLADAO1", 8) || (line[8] != '\t' && line[8] != ',')) goto done;
            separator = line[8];
            const char *header[7];
            if (split_row(line, separator, header) != 2 || !*header[1] ||
                strlen(header[1]) >= sizeof result->name) goto done;
            strcpy(result->name, header[1]);
            continue;
        }
        const char *fields[7] = {NULL, NULL, NULL, NULL, NULL, NULL, ""};
        const unsigned count = split_row(line, separator, fields);
        if (count < 6 || !add_item(result, fields)) goto done;
    }
    ok = result->count && !ferror(file);
done:
    return ok;
}

static void space(const char **cursor)
{
    while (isspace((unsigned char)**cursor)) ++*cursor;
}

static bool take(const char **cursor, char c)
{
    space(cursor);
    if (**cursor != c) return false;
    ++*cursor;
    return true;
}

static bool json_string(const char **cursor, char *out, size_t capacity)
{
    if (!take(cursor, '"')) return false;
    size_t used = 0;
    while (**cursor && **cursor != '"') {
        unsigned char c = (unsigned char)*(*cursor)++;
        if (c < 32) return false;
        if (c == '\\') {
            c = (unsigned char)*(*cursor)++;
            if (c == 'u') {
                unsigned value = 0;
                for (unsigned i = 0; i < 4; ++i) {
                    unsigned char hex = (unsigned char)**cursor;
                    if (!isxdigit(hex)) return false;
                    ++*cursor;
                    value = value * 16 + (hex <= '9' ? hex - '0' : tolower(hex) - 'a' + 10);
                }
                if (!out) continue;
                if (value < 32 || (value >= 0xd800 && value <= 0xdfff)) return false;
                if (value >= 0x800) {
                    if (used + 3 >= capacity) return false;
                    out[used++] = (char)(0xe0 | (value >> 12));
                    out[used++] = (char)(0x80 | ((value >> 6) & 63));
                    c = (unsigned char)(0x80 | (value & 63));
                } else if (value >= 128) {
                    if (used + 2 >= capacity) return false;
                    out[used++] = (char)(0xc0 | (value >> 6));
                    c = (unsigned char)(0x80 | (value & 63));
                } else c = (unsigned char)value;
            } else if (!c || (!strchr("\"\\/", c) && (out || !strchr("bfnrt", c)))) return false;
        }
        if (out) {
            if (used + 1 >= capacity) return false;
            out[used++] = (char)c;
        }
    }
    if (**cursor != '"') return false;
    ++*cursor;
    if (out) out[used] = 0;
    return true;
}

static bool skip_value(const char **cursor, unsigned depth)
{
    if (!depth) return false;
    space(cursor);
    if (**cursor == '"') return json_string(cursor, NULL, 0);
    if (**cursor == '{' || **cursor == '[') {
        const bool object = *(*cursor)++ == '{';
        const char close = object ? '}' : ']';
        if (take(cursor, close)) return true;
        do {
            if (object && (!json_string(cursor, NULL, 0) || !take(cursor, ':'))) return false;
            if (!skip_value(cursor, depth - 1)) return false;
        } while (take(cursor, ','));
        return take(cursor, close);
    }
    for (unsigned i = 0; i < 3; ++i) {
        const char *s = (const char *[]){"null", "true", "false"}[i];
        if (!strncmp(*cursor, s, strlen(s))) { *cursor += strlen(s); return true; }
    }
    const char *n = *cursor;
    if (*n == '-') ++n;
    if (!isdigit((unsigned char)*n)) return false;
    if (*n == '0') ++n;
    else while (isdigit((unsigned char)*n)) ++n;
    if (*n == '.') {
        if (!isdigit((unsigned char)*++n)) return false;
        while (isdigit((unsigned char)*n)) ++n;
    }
    if (*n == 'e' || *n == 'E') {
        ++n;
        if (*n == '+' || *n == '-') ++n;
        if (!isdigit((unsigned char)*n)) return false;
        while (isdigit((unsigned char)*n)) ++n;
    }
    *cursor = n;
    return true;
}

static bool json_item(const char **cursor, Library *result)
{
    if (!take(cursor, '{')) return false;
    char values[7][LIBRARY_URL] = {"", "", "", "", "0", "ALL", ""};
    const char *const keys[] = {"id", "title_id", "name", "download_url", "download_size_bytes", "region", "sha256"};
    unsigned seen = 0;
    do {
        char key[64];
        if (!json_string(cursor, key, sizeof key) || !take(cursor, ':')) return false;
        space(cursor);
        unsigned i = 0;
        while (i < 7 && strcmp(key, keys[i])) ++i;
        if (i == 7) {
            if (!skip_value(cursor, 12)) return false;
        } else {
            if (seen & (1U << i)) return false;
            seen |= 1U << i;
            if ((i == 4 || i == 5 || i == 6) && !strncmp(*cursor, "null", 4)) *cursor += 4;
            else if (i == 4) {
                size_t n = strspn(*cursor, "0123456789");
                if (!n || n > 20) return false;
                memcpy(values[i], *cursor, n);
                values[i][n] = 0;
                *cursor += n;
            } else if (!json_string(cursor, values[i], sizeof values[i])) return false;
        }
    } while (take(cursor, ','));
    const char *fields[7];
    for (unsigned i = 0; i < 7; ++i) fields[i] = values[i];
    return take(cursor, '}') && add_item(result, fields);
}

static bool read_json(FILE *file, Library *result)
{
    char *text = malloc(LIBRARY_BYTES + 2);
    if (!text) return false;
    const size_t n = fread(text, 1, LIBRARY_BYTES + 1, file);
    text[n] = 0;
    const char *cursor = text;
    unsigned seen = 0;
    bool ok = false;
    if (n > LIBRARY_BYTES || ferror(file) || memchr(text, 0, n) || !take(&cursor, '{')) goto done;
    do {
        char key[64];
        if (!json_string(&cursor, key, sizeof key) || !take(&cursor, ':')) goto done;
        if (!strcmp(key, "library")) {
            if ((seen & 1) || !json_string(&cursor, result->name, sizeof result->name) || !*result->name) goto done;
            seen |= 1;
        } else if (!strcmp(key, "items")) {
            if ((seen & 2) || !take(&cursor, '[')) goto done;
            seen |= 2;
            do { if (!json_item(&cursor, result)) goto done; } while (take(&cursor, ','));
            if (!take(&cursor, ']')) goto done;
        } else if (!skip_value(&cursor, 12)) goto done;
    } while (take(&cursor, ','));
    if (!take(&cursor, '}')) goto done;
    space(&cursor);
    ok = seen == 3 && result->count && !*cursor;
done:
    free(text);
    return ok;
}

bool library_read(const char *path, Library *result)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    int peek;
    do { peek = fgetc(file); } while (peek != EOF && isspace(peek));
    rewind(file);
    result->count = 0;
    const bool ok = peek == '{' ? read_json(file, result) : read_rows(file, result);
    fclose(file);
    return ok;
}
