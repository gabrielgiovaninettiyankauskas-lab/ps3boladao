#include "play_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(playable_category("HG"));
    assert(playable_category("1P") && playable_category("2P"));
    assert(!playable_category("GD") && !playable_category("2D") && !playable_category("SD") && !playable_category("PP"));
    assert(!play_id_valid("BOLD00001") && !play_id_valid("../EBOOT") && !play_id_valid(NULL));
    assert(play_requires_xmb("NPUB31470","HG"));
    assert(play_requires_xmb("SLUS12345","1P"));
    assert(!play_requires_xmb("HOMEB0001","HG"));
    puts("play policy: executable categories, exact IDs, system launch routes OK");
}
