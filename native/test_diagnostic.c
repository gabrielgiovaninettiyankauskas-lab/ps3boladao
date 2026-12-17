#include "diagnostic.h"
#include <assert.h>
int main(void) {
    assert(diagnostic_title("NPUB31470"));
    assert(!diagnostic_title("../tokenn"));
    assert(!diagnostic_title("ABC"));
    assert(!diagnostic_title(NULL));
    Transfer a = {.state = DOWNLOADING, .received = 100, .total = 1000};
    Transfer b = a; b.received = 200;
    assert(!diagnostic_changed("NPUB31470", a, "NPUB31470", b));
    b.state = FAILED; b.code = 23; b.detail = -1;
    assert(diagnostic_changed("NPUB31470", a, "NPUB31470", b));
    assert(diagnostic_changed("NPUB31470", a, "NPUB30825", a));
    assert(!diagnostic_changed("", a, "bad", b));
    char line[128];
    assert(diagnostic_format(line, sizeof line, diagnostic_state(b.state), "NPUB31470", b));
    assert(!strcmp(line, "NPUB31470 ERRO BOL-023 FFFFFFFF 200/1000"));
    assert(!diagnostic_format(line, 5, "ERRO", "NPUB31470", b));
    assert(!strcmp(diagnostic_action(PAUSED), "CONTINUAR"));
    assert(!strcmp(diagnostic_action(EXPORTED), "INSTALAR"));
    assert(diagnostic_action(IDLE) == NULL);
}
