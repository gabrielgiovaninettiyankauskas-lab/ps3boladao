#include "boot_progress.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    /* Faixas contiguas, crescentes, de 0 a 100. */
    assert(boot_stage_start[0] == 0);
    assert(boot_stage_end[BOOT_STAGES - 1] == 100);
    for (unsigned i = 0; i < BOOT_STAGES; ++i) {
        assert(boot_stage_start[i] < boot_stage_end[i]);
        if (i) assert(boot_stage_start[i] == boot_stage_end[i - 1]);
        assert(boot_stage_done_percent(i) == boot_stage_end[i]);
    }
    /* Inicio de etapa = piso da faixa; fim = teto; nunca passa do teto. */
    for (unsigned i = 0; i < BOOT_STAGES; ++i) {
        assert(boot_percent(i, 0, 10) == boot_stage_start[i]);
        assert(boot_percent(i, 10, 10) == boot_stage_end[i]);
        assert(boot_percent(i, 999, 10) == boot_stage_end[i]);
        assert(boot_percent(i, 5, 0) == boot_stage_start[i]);
        unsigned previous = boot_stage_start[i];
        for (unsigned done = 0; done <= 20; ++done) {
            const unsigned percent = boot_percent(i, done, 20);
            assert(percent >= previous && percent <= boot_stage_end[i]);
            previous = percent;
        }
    }
    /* 100 so no fim da ultima etapa (ou etapa alem do mapa). */
    for (unsigned i = 0; i + 1 < BOOT_STAGES; ++i)
        assert(boot_percent(i, 10, 10) < 100);
    assert(boot_percent(BOOT_STAGES - 1, 9, 10) < 100);
    assert(boot_percent(BOOT_STAGES - 1, 10, 10) == 100);
    assert(boot_percent(BOOT_STAGES, 0, 0) == 100);
    /* Sub-progresso das bibliotecas: 10 fontes dentro de 38..62. */
    assert(boot_percent(4, 0, 10) == 38);
    assert(boot_percent(4, 5, 10) == 50);
    assert(boot_percent(4, 10, 10) == 62);
    /* Codigos de erro formatados e estaveis. */
    char code[16];
    boot_error_code(code, sizeof code, BOL_BOOT_VIDEO);
    assert(!strcmp(code, "BOL-BOOT-01"));
    boot_error_code(code, sizeof code, BOL_BOOT_LIBRARY);
    assert(!strcmp(code, "BOL-BOOT-07"));
    boot_error_code(code, sizeof code, BOL_BOOT_STORAGE);
    assert(!strcmp(code, "BOL-BOOT-09"));
    return 0;
}
