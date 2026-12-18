#ifndef BOLADAO_SEARCH_MODE_H
#define BOLADAO_SEARCH_MODE_H

/* Busca como modo proprio (0.5.3): navegar na vitrine nunca digita.
   O teclado so existe dentro do modo de escrita, aberto ao selecionar
   a caixa Pesquisar. Este cabecalho concentra a maquina de estados
   pura (grade de teclas, inserir/apagar, confirmar/cancelar) para o
   teste de host provar as transicoes sem o console. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define BOLADAO_KEY_COLS 10
#define BOLADAO_KEY_ROWS 4
#define BOLADAO_KEY_COUNT (BOLADAO_KEY_COLS * BOLADAO_KEY_ROWS)

/* Grade 10x4: letras, numeros e acoes nomeadas na ultima linha. */
static const char *const boladao_keys[BOLADAO_KEY_COUNT] = {
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J",
    "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T",
    "U", "V", "W", "X", "Y", "Z", "0", "1", "2", "3",
    "4", "5", "6", "7", "8", "9", "Espaco", "Apagar", "Limpar", "Buscar"
};
#define BOLADAO_KEY_SPACE 36
#define BOLADAO_KEY_BACKSPACE 37
#define BOLADAO_KEY_CLEAR 38
#define BOLADAO_KEY_CONFIRM 39

typedef enum {
    BOLADAO_SEARCH_IDLE,     /* vitrine: setas navegam, nada digita */
    BOLADAO_SEARCH_FOCUSED,  /* caixa Pesquisar selecionada */
    BOLADAO_SEARCH_EDITING,  /* teclado aberto, escrevendo */
    BOLADAO_SEARCH_RESULTS   /* lista vertical de resultados */
} BoladaoSearchState;

typedef enum {
    BOLADAO_SEARCH_NONE,
    BOLADAO_SEARCH_OPEN,     /* abrir o teclado */
    BOLADAO_SEARCH_CONFIRM,  /* confirmar e abrir resultados */
    BOLADAO_SEARCH_CANCEL,   /* cancelar e restaurar o termo */
    BOLADAO_SEARCH_CLOSE     /* fechar resultados e limpar */
} BoladaoSearchAction;

/* Move a selecao: grade 10x4 de caracteres (0-35, ultima linha so
   6 teclas) + linha de acoes largas Espaco/Apagar/Limpar/Buscar
   (36-39), cada uma com caixa larga para o texto nao vazar. */
static inline unsigned boladao_key_move(unsigned selection, int dx, int dy)
{
    if (selection >= BOLADAO_KEY_SPACE) {
        int col = (int)selection - BOLADAO_KEY_SPACE + dx;
        if (dy < 0) {
            static const unsigned up[4] = {31, 33, 35, 35};
            return up[selection - BOLADAO_KEY_SPACE];
        }
        if (col < 0) col = 0;
        if (col > 3) col = 3;
        return BOLADAO_KEY_SPACE + (unsigned)col;
    }
    int col = (int)(selection % BOLADAO_KEY_COLS) + dx;
    int row = (int)(selection / BOLADAO_KEY_COLS) + dy;
    if (row > 3) return BOLADAO_KEY_SPACE + (unsigned)(col > 5 ? 3 : col / 2);
    if (col < 0) col = 0;
    if (col >= BOLADAO_KEY_COLS) col = BOLADAO_KEY_COLS - 1;
    if (row < 0) row = 0;
    if (row == 3 && col > 5) col = 5;
    return (unsigned)(row * BOLADAO_KEY_COLS + col);
}

/* Aplica uma tecla ao termo. Retorna a acao pedida pela tecla:
   CONFIRM na tecla Buscar, NONE nas demais. */
static inline BoladaoSearchAction boladao_key_apply(char *term, size_t capacity,
                                                    unsigned key)
{
    size_t length = strlen(term);
    if (key == BOLADAO_KEY_CONFIRM) return BOLADAO_SEARCH_CONFIRM;
    if (key == BOLADAO_KEY_BACKSPACE) {
        if (length) term[length - 1] = 0;
        return BOLADAO_SEARCH_NONE;
    }
    if (key == BOLADAO_KEY_CLEAR) {
        term[0] = 0;
        return BOLADAO_SEARCH_NONE;
    }
    if (key >= BOLADAO_KEY_COUNT) return BOLADAO_SEARCH_NONE;
    const char c = key == BOLADAO_KEY_SPACE ? ' ' : boladao_keys[key][0];
    if (c == ' ' && (!length || term[length - 1] == ' '))
        return BOLADAO_SEARCH_NONE;
    if (length + 1 < capacity) {
        term[length] = c;
        term[length + 1] = 0;
    }
    return BOLADAO_SEARCH_NONE;
}

#endif
