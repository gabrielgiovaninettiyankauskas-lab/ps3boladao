#include "search_suggest.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *id; const char *name; } Row;

int main(void)
{
    /* "ASSA" precisa trazer Assassin's Creed na frente, como numa
       pesquisa de verdade; quem so contem o termo vem depois. */
    const Row rows[] = {
        {"1", "Class Act Racing"},
        {"2", "Assassin's Creed IV: Black Flag"},
        {"3", "Assassin's Creed II"},
        {"4", "Grand Theft Auto IV"},
        {"5", "Far Cry 3"},
        {"6", "The Amazing Spider-Man"},
        {"7", "Assassin's Creed: Revelations"},
        {"8", "Castlevania: Lords of Shadow"},
    };
    const unsigned candidates[] = {0, 1, 2, 3, 4, 5, 6, 7};
    unsigned out[10];

    unsigned n = boladao_suggest(rows, sizeof rows[0],
                                 offsetof(Row, name), candidates, 8,
                                 "ASSA", out, 10);
    assert(n == 4);
    assert(out[0] == 1 && out[1] == 2 && out[2] == 6);
    assert(out[3] == 0); /* Class Act so contem "assa" */

    /* Inicio de palavra ganha de "contem": "cry" acha Far Cry 3. */
    n = boladao_suggest(rows, sizeof rows[0], offsetof(Row, name),
                        candidates, 8, "CRY", out, 10);
    assert(n == 1 && out[0] == 4);

    /* Sem apostrofo e com espaco: "assassins creed" casa igual. */
    n = boladao_suggest(rows, sizeof rows[0], offsetof(Row, name),
                        candidates, 8, "ASSASSINS CREED", out, 10);
    assert(n == 3 && out[0] == 1);

    /* Teto de 10 sugestoes mesmo com centenas de candidatos. */
    static Row many[300];
    static char names[300][32];
    static unsigned many_candidates[300];
    for (unsigned i = 0; i < 300; ++i) {
        snprintf(names[i], sizeof names[i], "Assassin Game %u", i);
        many[i].name = names[i];
        many_candidates[i] = i;
    }
    n = boladao_suggest(many, sizeof many[0], offsetof(Row, name),
                        many_candidates, 300, "ASSA", out, 10);
    assert(n == 10);
    for (unsigned i = 0; i < 10; ++i) assert(out[i] == i);

    /* Termo vazio ou sem casamento: nenhuma sugestao. */
    assert(boladao_suggest(rows, sizeof rows[0], offsetof(Row, name),
                           candidates, 8, "", out, 10) == 0);
    assert(boladao_suggest(rows, sizeof rows[0], offsetof(Row, name),
                           candidates, 8, "ZZZZ", out, 10) == 0);
    assert(boladao_search_rank("Far Cry 3", "FAR") == 0);
    assert(boladao_search_rank("Far Cry 3", "CRY") == 1);
    assert(boladao_search_rank("Far Cry 3", "ARCR") == 2);
    assert(boladao_search_rank("Far Cry 3", "GTA") == -1);

    puts("search suggestions: ok");
    return 0;
}
