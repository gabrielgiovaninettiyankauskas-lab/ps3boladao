#include "pkg_layout.h"
#include <assert.h>

int main(void)
{
    unsigned char header[PKG_HEADER_BYTES] = {
        [0] = 0x7f, [1] = 'P', [2] = 'K', [3] = 'G',
        [30] = 1, [38] = 0, [39] = 128, [47] = 96
    };
    assert(pkg_payload_length(header, sizeof header) == 256);
    memcpy(header + 48, "UP0001-BKRM00001_00-0000000000000000", 36);
    assert(pkg_matches_title(header, sizeof header, "BKRM00001"));
    assert(!pkg_matches_title(header, sizeof header, "DRTR00001"));
    assert(!pkg_matches_title(header, 40, "BKRM00001"));
    assert(pkg_payload_length(header, sizeof header - 1) == 0);
    header[0] = 0;
    assert(pkg_payload_length(header, sizeof header) == 0);
    header[0] = 0x7f;
    header[47] = 129;
    assert(pkg_payload_length(header, sizeof header) == 0);
    header[47] = 0;
    assert(pkg_payload_length(header, sizeof header) == 0);
    header[47] = 96;
    header[32] = 255;
    assert(pkg_payload_length(header, sizeof header) == 0);
    header[32] = 0;
    header[24] = 255;
    assert(pkg_payload_length(header, sizeof header) == 0);
    assert(pkg_content_range("bytes 96-255/256", 96, 256));
    assert(!pkg_content_range("bytes 0-255/256", 96, 256));
    assert(!pkg_content_range("bytes 96-250/256", 96, 256));
    assert(!pkg_content_range("bytes 96-255/257", 96, 256));
    assert(!pkg_content_range("bytes 256-255/256", 256, 256));
    assert(pkg_protected_title("NPUB31790", "título sem nome"));
    assert(pkg_protected_title("NPUD20946", ""));
    assert(pkg_protected_title("ABCD12345", "GTA: San-Andreas (PS2)"));
    assert(pkg_protected_title("BOLD00001", NULL));
    assert(!pkg_protected_title("NPUB12345", "Grand Theft Auto IV"));
    const uint64_t big = 9ULL << 30;
    unsigned char large[PKG_HEADER_BYTES] = {0x7f, 'P', 'K', 'G'};
    memcpy(large + 48, "UP0001-BKRM00001_00-0000000000000000", 36);
    for (unsigned i = 0; i < 8; ++i) {
        large[31-i] = (unsigned char)(big >> (8*i));
        large[39-i] = (unsigned char)(128ULL >> (8*i));
        large[47-i] = (unsigned char)((big-128) >> (8*i));
    }
    assert(pkg_checked_size(large, sizeof large, big, big, "BKRM00001") == big);
    assert(!pkg_checked_size(large, sizeof large, (uint32_t)big, big, "BKRM00001"));
    assert(!pkg_checked_size(large, sizeof large, big-1, big, "BKRM00001"));
    assert(!pkg_checked_size(large, sizeof large, big, big, "DRTR00001"));
    assert(pkg_space_needed(big, 0) == 2 * big + PKG_RESERVE);
    assert(pkg_space_needed(big, big / 2) == big + big / 2 + PKG_RESERVE);
}
