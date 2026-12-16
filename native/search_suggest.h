#ifndef BOLADAO_SEARCH_SUGGEST_H
#define BOLADAO_SEARCH_SUGGEST_H

/* Sugestoes de pesquisa (0.5.1): dado o termo digitado, devolve ate
   `max` candidatos ranqueados como num campo de busca de verdade:
   0 = nome comeca com o termo ("ASSA" -> Assassin's Creed...),
   1 = alguma palavra do nome comeca com o termo,
   2 = termo aparece no meio do nome.
   Comparacao sem caixa, sem acentos e sem pontuacao/espacos, para
   "assassins" casar com "Assassin's" e "far cry" com "Far Cry 3".
   Estavel: dentro do mesmo rank, a ordem original se mantem. */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static inline void boladao_search_fold(char *out, size_t capacity,
                                       const char *utf8)
{
    size_t used = 0;
    const unsigned char *p = (const unsigned char *)utf8;
    if (!capacity) return;
    while (*p && used + 1 < capacity) {
        unsigned cp = *p++;
        if (cp >= 0xC0 && cp <= 0xDF && (*p & 0xC0) == 0x80)
            cp = ((cp & 0x1F) << 6) | (*p++ & 0x3F);
        else if (cp >= 0x80) {
            while ((*p & 0xC0) == 0x80) ++p;
            continue;
        }
        if (cp >= 0xC0 && cp <= 0xFF) {
            static const char fold[] = "aaaaaaaceeeeiiiidnoooooxouuuuyts"
                                       "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
            cp = (unsigned char)fold[cp - 0xC0];
        }
        if (cp >= 'A' && cp <= 'Z') cp += 32;
        if ((cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
            out[used++] = (char)cp;
    }
    out[used] = 0;
}

static inline int boladao_search_rank(const char *name, const char *term)
{
    char folded_name[128], folded_term[64];
    boladao_search_fold(folded_name, sizeof folded_name, name);
    boladao_search_fold(folded_term, sizeof folded_term, term);
    const size_t length = strlen(folded_term);
    if (!length || !*folded_name) return -1;
    if (!strncmp(folded_name, folded_term, length)) return 0;
    /* Inicio de palavra: dobra cada palavra separada do nome original. */
    const char *p = name;
    while (*p) {
        while (*p == ' ' || *p == ':' || *p == '-' || *p == '/') ++p;
        if (!*p) break;
        char word[64];
        size_t used = 0;
        while (*p && *p != ' ' && *p != ':' && *p != '-' && *p != '/' &&
               used + 1 < sizeof word)
            word[used++] = *p++;
        word[used] = 0;
        char folded_word[64];
        boladao_search_fold(folded_word, sizeof folded_word, word);
        if (!strncmp(folded_word, folded_term, length)) return 1;
        while (*p && *p != ' ' && *p != ':' && *p != '-' && *p != '/') ++p;
    }
    return strstr(folded_name, folded_term) ? 2 : -1;
}

/* `candidates` sao indices em `base` (structs com o nome em name_off).
   Escreve ate `max` indices em `out`, melhores primeiro. */
static inline unsigned boladao_suggest(const void *base, size_t stride,
                                       size_t name_off,
                                       const unsigned *candidates,
                                       unsigned count, const char *term,
                                       unsigned *out, unsigned max)
{
    unsigned used = 0;
    if (!max) return 0;
    for (int rank = 0; rank <= 2 && used < max; ++rank)
        for (unsigned i = 0; i < count && used < max; ++i) {
            const char *name = *(const char *const *)(
                (const char *)base + (size_t)candidates[i] * stride + name_off);
            if (name && boladao_search_rank(name, term) == rank)
                out[used++] = candidates[i];
        }
    return used;
}

#endif
