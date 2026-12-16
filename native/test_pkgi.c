#include "pkgi.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static PkgiGame games[PKGI_LIMIT];

int main(int argc, char **argv)
{
    assert(argc == 2);
    char path[256];
    snprintf(path, sizeof path, "%s/pkgi_games.txt", argv[1]);
    FILE *file = fopen(path, "wb");
    assert(file);
    fputs("EP0001-ABCD00001_00-0000000000000000,1,Jogo A (EUR),,,https://example.org/a.pkg,175,\n"
          "UP0001-ABCD00002_00-0000000000000000,1,Jogo A (USA),,,https://example.org/b.pkg,175,\n"
          "UP0001-ABCD00003_00-0000000000000000,2,Complemento,,,https://example.org/c.pkg,175,\n"
          "UP0001-ABCD00004_00-0000000000000000,1,Jogo B,,required,https://example.org/d.pkg,175,\n"
          "UP0001-BOLD00001_00-0000000000000000,1,Own App,,,https://example.org/e.pkg,175,\n", file);
    assert(fclose(file) == 0);
    bool truncated;
    assert(pkgi_read(argv[1], games, &truncated) == 2 && !truncated);
    assert(!strcmp(games[0].id, "ABCD00002") && !strcmp(games[0].local_id, "pkgi-abcd00002"));
    assert(!strcmp(games[0].url, "https://example.org/b.pkg") && games[0].bytes == 175);
    assert(!*games[1].url);
    /* Escalas sinteticas: 100, 1000, 5000 e 10000 registros.
       O teto do leitor e PKGI_LIMIT (8192); acima dele trunca e sinaliza. */
    const unsigned scales[] = {100, 1000, 5000, 10000};
    for (unsigned scale = 0; scale < sizeof scales / sizeof *scales; ++scale) {
        snprintf(path, sizeof path, "%s/pkgi_games.txt", argv[1]);
        file = fopen(path, "wb");
        assert(file);
        for (unsigned i = 0; i < scales[scale]; ++i)
            fprintf(file, "UP0001-TEST%05u_00-0000000000000000,1,Jogo %05u,,,"
                          "https://example.org/%u.pkg,175,\n", i, i, i);
        assert(fclose(file) == 0);
        const unsigned expected = scales[scale] < PKGI_LIMIT ? scales[scale] : PKGI_LIMIT;
        assert(pkgi_read(argv[1], games, &truncated) == expected);
        assert(truncated == (scales[scale] > PKGI_LIMIT));
    }
    /* Catalogo ausente: zero jogos, sem truncamento, sem travar. */
    snprintf(path, sizeof path, "%s/ausente", argv[1]);
    assert(pkgi_read(path, games, &truncated) == 0 && !truncated);
    /* Catalogo corrompido: lixo, linha gigante e uma linha valida. */
    snprintf(path, sizeof path, "%s/pkgi_games.txt", argv[1]);
    file = fopen(path, "wb");
    assert(file);
    fputs("lixo sem campos\n, , ,\n", file);
    for (unsigned i = 0; i < 6000; ++i) fputc('x', file);
    fputs("\nUP0001-ABCD00009_00-0000000000000000,1,Jogo Valido,,,"
          "https://example.org/v.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 1 && !truncated);
    assert(!strcmp(games[0].id, "ABCD00009"));

    snprintf(path, sizeof path, "%s/dbformat.txt", argv[1]);
    file = fopen(path, "wb");
    assert(file);
    fputs(";\r\nname;contentid;url;size\r\n", file);
    assert(fclose(file) == 0);
    snprintf(path, sizeof path, "%s/pkgi_games.txt", argv[1]);
    file = fopen(path, "wb");
    assert(file);
    fputs("Jogo C;UP0001-ABCD00005_00-0000000000000000;https://example.org/f.pkg;175\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 1);
    assert(!strcmp(games[0].name, "Jogo C") && !*games[0].url);
}
