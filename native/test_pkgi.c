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
