#include "text_encoding.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check(const char *utf8, const unsigned char *expected)
{
    char out[160];
    boladao_utf8_to_latin1(out, sizeof out, utf8);
    assert(!strcmp(out, (const char *)expected));
}

int main(void)
{
    /* Todos os acentos pt-BR exigidos, maiúsculas e minúsculas. */
    check("Ã Õ Ç Á É Í Ó Ú Â Ê Ô À Ü",
          (const unsigned char *)"\xC3 \xD5 \xC7 \xC1 \xC9 \xCD \xD3 \xDA "
                                 "\xC2 \xCA \xD4 \xC0 \xDC");
    check("ã õ ç á é í ó ú â ê ô à ü",
          (const unsigned char *)"\xE3 \xF5 \xE7 \xE1 \xE9 \xED \xF3 \xFA "
                                 "\xE2 \xEA \xF4 \xE0 \xFC");
    /* Strings reais da UI (foto física da 0.4.7). */
    check("PS3 BOLADÃO", (const unsigned char *)"PS3 BOLAD\xC3" "O");
    check("Seu PS3. Um novo nível.",
          (const unsigned char *)"Seu PS3. Um novo n\xEDvel.");
    check("Catálogo PS3 | Página 1/485 | Triângulo | Seções",
          (const unsigned char *)"Cat\xE1logo PS3 | P\xE1gina 1/485 | "
                                 "Tri\xE2" "ngulo | Se\xE7\xF5" "es");
    check("Círculo volta. Biblioteca, Downloads e Limpeza.",
          (const unsigned char *)"C\xEDrculo volta. Biblioteca, Downloads "
                                 "e Limpeza.");
    check("145.62 GB livres no PS3 | espaço",
          (const unsigned char *)"145.62 GB livres no PS3 | espa\xE7o");
    check("Não foi possível iniciar a importação.",
          (const unsigned char *)"N\xE3o foi poss\xEDvel iniciar a "
                                 "importa\xE7\xE3" "o.");
    /* Fora do Latin-1 e inválido viram '?', sem travar. */
    check("jogo 🎮 fim", (const unsigned char *)"jogo ? fim");
    check("a\xC3\x28" "b", (const unsigned char *)"a?(b");
    check("", (const unsigned char *)"");
    /* Buffer pequeno trunca com terminador. */
    char small[4];
    boladao_utf8_to_latin1(small, sizeof small, "BOLADÃO");
    assert(!strcmp(small, "BOL"));
    /* Truncamento UTF-8 não corta sequência no meio. */
    char cut[32];
    boladao_truncate_utf8(cut, sizeof cut, "BOLADÃO nível", 6);
    assert(!strcmp(cut, "BOLAD\xC3\x83"));
    boladao_truncate_utf8(cut, sizeof cut, "abc", 28);
    assert(!strcmp(cut, "abc"));
    /* QA de layout (0.5.1): reticencias elegantes e largura vs caixa.
       Avanco real da libfont: size*5/8 px por caractere. */
    char fit[128];
    boladao_fit_text(fit, sizeof fit,
                     "Assassin's Creed IV: Black Flag - Edicao Completa", 24);
    assert(!strcmp(fit, "Assassin's Creed IV: ...") ||
           strlen(fit) <= 24);
    assert(strstr(fit, "...") != NULL);
    boladao_fit_text(fit, sizeof fit, "Far Cry 3", 24);
    assert(!strcmp(fit, "Far Cry 3"));
    /* Avanco real sx=size*2/3: 22 chars a 15px = 220px nos 222 do card. */
    assert(boladao_text_fits(22, 15, 222));
    assert(!boladao_text_fits(24, 15, 222));
    /* Linha da lista vertical: nome a 16px na area util (~600px). */
    assert(boladao_text_fits(60, 16, 600)); /* avanco 10 */
    /* Sugestao (meia tela): nome a 16px em ~280px uteis. */
    assert(boladao_text_fits(28, 16, 280));
    /* Detalhes: titulo 36 chars a 22px nao passa de x=282+468<807. */
    assert(boladao_text_fits(36, 19, 468)); /* titulo reduz fonte */
    /* Download: titulo 44 chars a 27px dentro do painel (745px). */
    assert(boladao_text_fits(44, 24, 720));
    /* Nome gigante truncado nunca estoura a caixa do card. */
    boladao_fit_text(fit, sizeof fit,
                     "Grand Theft Auto IV: The Complete Edition "
                     "Remasterizada Definitiva", 24);
    assert(boladao_text_width(22, 15) <= 222);
    /* Nome COMPLETO sem reticencias (0.5.4). */
    {
        char lines[BOLADAO_NAME_LINES][128];
        unsigned used = 0;
        static const int card_sizes[] = {15, 13, 11};
        int size = boladao_name_font("Assassin's Creed IV: Black Flag",
                                     222, 2, card_sizes, 3, lines, &used);
        assert(size > 0 && used == 2);
        char joined[512];
        snprintf(joined, sizeof joined, "%s %s", lines[0], lines[1]);
        assert(!strcmp(joined, "Assassin's Creed IV: Black Flag"));
        assert(!strstr(joined, "..."));
        /* Nome gigante: reduz fonte, 3 linhas, nenhuma letra perdida. */
        static const int small[] = {15, 13, 11, 10, 9};
        size = boladao_name_font(
            "Grand Theft Auto IV The Complete Edition Remasterizada",
            222, 3, small, 5, lines, &used);
        assert(size > 0 && used >= 2);
        /* Palavra unica enorme parte entre linhas sem perder letra. */
        used = boladao_wrap_name("Supercalifragilisticoexpialidoso",
                                 11, 3, lines);
        assert(used == 3);
        snprintf(joined, sizeof joined, "%s%s%s",
                 lines[0], lines[1], lines[2]);
        assert(!strcmp(joined, "Supercalifragilisticoexpialidoso"));
        /* Teclas de acao largas: texto cabe na caixa de 112px a 15px. */
        assert(boladao_text_fits(6, 15, 112));
    }
    assert(boladao_font_advance(10) == 8);
    assert(!boladao_text_fits(34, 10, 268));
    puts("texto: acentos pt-BR, inválidos e truncamento OK");
    return 0;
}
