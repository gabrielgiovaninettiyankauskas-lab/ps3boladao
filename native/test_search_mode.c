#include "search_mode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char term[13] = "";
    /* Grade: bordas travam, sem wrap aleatorio. */
    assert(boladao_key_move(0, -1, 0) == 0);
    assert(boladao_key_move(0, 0, -1) == 0);
    assert(boladao_key_move(9, 1, 0) == 9);
    assert(boladao_key_move(39, 0, 1) == 39);
    assert(boladao_key_move(0, 1, 1) == 11);
    /* Acoes em linha larga: desce dos digitos, anda, volta. */
    assert(boladao_key_move(33, 0, 1) == BOLADAO_KEY_BACKSPACE);
    assert(boladao_key_move(BOLADAO_KEY_SPACE, 1, 0) == BOLADAO_KEY_BACKSPACE);
    assert(boladao_key_move(BOLADAO_KEY_CONFIRM, 1, 0) == BOLADAO_KEY_CONFIRM);
    assert(boladao_key_move(BOLADAO_KEY_CONFIRM, 0, -1) == 35);
    assert(boladao_key_move(39, 0, 1) == 39);
    /* Escrever ASSA, espaco, apagar, limpar, confirmar. */
    assert(boladao_key_apply(term, sizeof term, 0) == BOLADAO_SEARCH_NONE);
    assert(boladao_key_apply(term, sizeof term, 18) == BOLADAO_SEARCH_NONE);
    assert(boladao_key_apply(term, sizeof term, 18) == BOLADAO_SEARCH_NONE);
    assert(boladao_key_apply(term, sizeof term, 0) == BOLADAO_SEARCH_NONE);
    assert(!strcmp(term, "ASSA"));
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_SPACE) == BOLADAO_SEARCH_NONE);
    assert(!strcmp(term, "ASSA "));
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_SPACE) == BOLADAO_SEARCH_NONE);
    assert(!strcmp(term, "ASSA "));
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_BACKSPACE) == BOLADAO_SEARCH_NONE);
    assert(!strcmp(term, "ASSA"));
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_CONFIRM) == BOLADAO_SEARCH_CONFIRM);
    assert(!strcmp(term, "ASSA"));
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_CLEAR) == BOLADAO_SEARCH_NONE);
    assert(!*term);
    /* Espaco inicial e tecla invalida nao alteram nada. */
    assert(boladao_key_apply(term, sizeof term, BOLADAO_KEY_SPACE) == BOLADAO_SEARCH_NONE);
    assert(boladao_key_apply(term, sizeof term, 999) == BOLADAO_SEARCH_NONE);
    assert(!*term);
    puts("search mode: ok");
    return 0;
}
