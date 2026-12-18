#include "cover_url.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void expect(unsigned stage, const char *name, const char *id,
                   const char *region, const char *url)
{
    char out[320];
    assert(boladao_cover_url(out, sizeof out, stage, name, id, region));
    assert(!strcmp(out, url));
}

int main(void)
{
    char out[320];
    /* Destaques: capa leve cover primeiro, nunca coverM. */
    expect(0, "Grand Theft Auto IV", "NPUB30127", "USA",
           "https://art.gametdb.com/ps3/cover/US/NPUB30127.jpg");
    /* Etapa 1 seria US, mas regiao USA ja e US: pula. */
    expect(2, "Grand Theft Auto IV", "NPUB30127", "USA",
           "https://art.gametdb.com/ps3/cover/US/BLUS30127.jpg");
    expect(0, "Far Cry 3", "NPUB31188", "USA",
           "https://art.gametdb.com/ps3/cover/US/NPUB31188.jpg");
    expect(2, "Far Cry 3", "NPEB01133", "EUR",
           "https://art.gametdb.com/ps3/cover/EN/BLES01138.jpg");
    expect(0, "Assassin's Creed IV: Black Flag", "NPUB31386", "USA",
           "https://art.gametdb.com/ps3/cover/US/NPUB31386.jpg");
    expect(2, "Assassin's Creed IV: Black Flag", "NPUB31386", "USA",
           "https://art.gametdb.com/ps3/cover/US/BLUS31193.jpg");
    expect(1, "Assassin's Creed IV: Black Flag", "NPEB01882", "EUR",
           "https://art.gametdb.com/ps3/cover/US/NPEB01882.jpg");
    expect(3, "Assassin's Creed IV: Black Flag", "NPEB01882", "EUR",
           "https://art.gametdb.com/ps3/cover/US/BLES01882.jpg");
    expect(5, "Assassin's Creed IV: Black Flag", "NPEB01882", "EUR",
           "http://art.gametdb.com/ps3/cover/EN/BLES01882.jpg");
    /* Far Cry 4 e Blood Dragon: disco/digital conhecidos. */
    expect(2, "Far Cry 4", "NPUB31470", "USA",
           "https://art.gametdb.com/ps3/cover/US/BLUS31420.jpg");
    expect(2, "Far Cry 3: Blood Dragon", "NPUB31142", "EUR",
           "https://art.gametdb.com/ps3/cover/EN/NPEB01322.jpg");
    /* Black Flag sem Assassin nao casa capa de outro jogo. */
    assert(!boladao_cover_url(out, sizeof out, 2, "Black Flag",
                              "NPUB00001", "USA"));
    /* Jogo comum: so ID do catalogo, cadeia para sem inventar disco. */
    expect(0, "God of War: Ascension", "BCUS98232", "USA",
           "https://art.gametdb.com/ps3/cover/US/BCUS98232.jpg");
    assert(!boladao_cover_url(out, sizeof out, 2, "God of War: Ascension",
                              "BCUS98232", "USA"));
    assert(!boladao_cover_url(out, sizeof out, 6, "Far Cry 3",
                              "NPUB31188", "USA"));
    assert(!boladao_cover_url(out, sizeof out, 1, "Far Cry 3",
                              "NPUB31188", "USA"));
    assert(!boladao_cover_url(out, sizeof out, 0, "Far Cry 3", "", "USA"));
    assert(!strcmp(boladao_cover_language("JPN"), "JA"));
    assert(!strcmp(boladao_cover_language(NULL), "EN"));
    unsigned next = 1;
    assert(boladao_cover_next(out, sizeof out, &next, "God of War: Ascension", "BCUS98232", "USA"));
    assert(next == 4 && !strcmp(out, "http://art.gametdb.com/ps3/cover/US/BCUS98232.jpg"));
    next = 1;
    assert(boladao_cover_next(out, sizeof out, &next, "Far Cry 3", "NPUB31188", "USA"));
    assert(next == 2 && !strcmp(out, "https://art.gametdb.com/ps3/cover/US/BLUS30687.jpg"));
    next = 1;
    assert(boladao_cover_next_mapped(out, sizeof out, &next, "Jogo exemplo", "NPUB12345", "USA", "BLUS12345"));
    assert(next == 2 && !strcmp(out, "https://art.gametdb.com/ps3/cover/US/BLUS12345.jpg"));
    next = 0;
    assert(boladao_cover_next_preferred(out, sizeof out, &next, "Far Cry 3", "NPUB30825", "USA", "BLUS30687"));
    assert(next == 0 && !strcmp(out, "https://art.gametdb.com/ps3/cover/US/BLUS30687.jpg"));
    ++next;
    assert(boladao_cover_next_preferred(out, sizeof out, &next, "Far Cry 3", "NPUB30825", "USA", "BLUS30687"));
    assert(next == 2 && !strcmp(out, "https://art.gametdb.com/ps3/cover/US/NPUB30825.jpg"));
    next = 0;
    assert(boladao_cover_next_preferred(out, sizeof out, &next, "Jogo exemplo", "NPUB12345", "USA", NULL));
    assert(next == 2 && !strcmp(out,"https://art.gametdb.com/ps3/cover/US/NPUB12345.jpg"));
    puts("cover url: ok");
    return 0;
}
