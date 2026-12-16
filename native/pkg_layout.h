#ifndef BOLADAO_PKG_LAYOUT_H
#define BOLADAO_PKG_LAYOUT_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <inttypes.h>
#include <ctype.h>
#include <stdbool.h>

#define PKG_HEADER_BYTES 96
#define PKG_SIZE_LIMIT (64ULL * 1024 * 1024 * 1024)
#define PKG_RESERVE (256ULL * 1024 * 1024)

static inline int pkg_protected_title(const char *title_id, const char *label)
{
    static const char *const ids[] = {
        "BOLD00001", "NP00PKGI3", "BLUS31584", "BLES02219", "BLJM61327",
        "NPEB02369", "NPUB31790", "NPUD20946", "NPED00070", "SLUS20946", "SLES52541",
    };
    for (unsigned i = 0; title_id && i < sizeof ids / sizeof ids[0]; ++i)
        if (!strcmp(title_id, ids[i])) return true;

    char name[128];
    unsigned length = 0;
    for (const unsigned char *p = (const unsigned char *)label;
         p && *p && length < sizeof name - 1; ++p)
        if (isalnum(*p)) name[length++] = (char)tolower(*p);
    name[length] = 0;
    return strstr(name, "sanandreas") != NULL;
}

static inline uint64_t pkg_space_needed(uint64_t size, uint64_t already_written)
{
    return size * 2 - already_written + PKG_RESERVE;
}

static inline uint64_t pkg_uint64(const unsigned char *bytes)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i) value = (value << 8) | bytes[i];
    return value;
}

static inline uint64_t pkg_payload_length(const unsigned char *header, size_t length)
{
    if (length < PKG_HEADER_BYTES || memcmp(header, "\x7f" "PKG", 4)) return 0;
    const uint64_t size = pkg_uint64(header + 24);
    const uint64_t offset = pkg_uint64(header + 32);
    const uint64_t data = pkg_uint64(header + 40);
    if (size < 128 || size > PKG_SIZE_LIMIT || offset < 128 ||
        offset > size || !data || data > size - offset)
        return 0;
    return size;
}

static inline int pkg_matches_title(const unsigned char *header, size_t length, const char *title)
{
    return !*title || (length >= PKG_HEADER_BYTES && header[54] == '-' &&
        !memcmp(header + 55, title, 9) && header[64] == '_');
}

/* Compare actual filesystem length, not truncated 32-bit offsets. */
static inline uint64_t pkg_checked_size(const unsigned char *header, size_t length,
                                        uint64_t actual, uint64_t expected,
                                        const char *title)
{
    if (!actual || !title || pkg_payload_length(header, length) != actual ||
        (expected && expected != actual) || !pkg_matches_title(header, length, title))
        return 0;
    return actual;
}

static inline int pkg_content_range(const char *header, uint64_t offset, uint64_t size)
{
    char expected[92];
    if (!offset || offset >= size || size > PKG_SIZE_LIMIT) return 0;
    snprintf(expected, sizeof expected, "bytes %" PRIu64 "-%" PRIu64 "/%" PRIu64,
             offset, size - 1, size);
    return strcmp(header, expected) == 0;
}

#endif
