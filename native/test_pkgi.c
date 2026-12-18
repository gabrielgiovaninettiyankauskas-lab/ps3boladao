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
          "UP0001-ABCD00004_00-0000000000000000,1,Jogo B,,required,http://zeus.dl.playstation.net/cdn/test.pkg,175,\n"
          "UP0001-BOLD00001_00-0000000000000000,1,Own App,,,https://example.org/e.pkg,175,\n", file);
    assert(fclose(file) == 0);
    bool truncated;
    assert(pkgi_read(argv[1], games, &truncated) == 2 && !truncated);
    assert(!strcmp(games[0].id, "ABCD00002") && !strcmp(games[0].local_id, "pkgi-abcd00002"));
    assert(!strcmp(games[0].url, "https://example.org/b.pkg") && games[0].bytes == 175);
    assert(!strcmp(games[1].url, "http://zeus.dl.playstation.net/cdn/test.pkg"));
    assert(library_psn_http("http://ares.dl.playstation.net/cdn/test.pkg"));
    assert(!library_psn_http("http://zeus.dl.playstation.net.example/cdn/test.pkg"));
    assert(!library_psn_http("http://zeus.dl.playstation.net/forged.pkg"));
    assert(!library_psn_http("http://example.org/cdn/test.pkg"));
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
    assert(!strcmp(games[0].name, "Jogo C") && *games[0].url);

    /* Variantes reais do PKGi: o arquivo do console do usuario e um
       pkgi.txt de 3932 linhas que o parser antigo zerava. */
    char games_path[256], dbformat_path[256];
    snprintf(games_path, sizeof games_path, "%s/pkgi_games.txt", argv[1]);
    snprintf(dbformat_path, sizeof dbformat_path, "%s/dbformat.txt", argv[1]);
    snprintf(path, sizeof path, "%s/pkgi.txt", argv[1]);

    /* 1) pkgi.txt com ponto e virgula, sem dbformat, BOM, CRLF, aspas,
          espacos no tipo e contentid em minusculas. */
    remove(games_path); remove(dbformat_path);
    file = fopen(path, "wb"); assert(file);
    fputs("\xEF\xBB\xBFup0001-abcd00011_00-0000000000000000; 1 ;\"Jogo D (USA)\";desc;;https://example.org/g.pkg;175;\r\n"
          "EP0001-ABCD00012_00-0000000000000000;2;DLC;desc;;https://example.org/h.pkg;175;\r\n", file);
    assert(fclose(file) == 0);
    PkgiDiag diag;
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 1);
    assert(!strcmp(games[0].id, "ABCD00011") && !strcmp(games[0].name, "Jogo D (USA)"));
    assert(!strcmp(games[0].url, "https://example.org/g.pkg"));

    /* 2) dbformat com pipe e TITLE ID, sem contentid (formato do README
          do PKGi): nome;TITLE ID;... com TYPE em maiusculas. */
    remove(path);
    file = fopen(dbformat_path, "wb"); assert(file);
    fputs("|\nname|TITLE ID|REGION|description|AUTHOR|TYPE|url|rap|size\n", file);
    assert(fclose(file) == 0);
    file = fopen(path, "wb"); assert(file);
    fputs("Jogo E|ABCD00013|USA|desc|autor|1|https://example.org/i.pkg||175\n"
          "Tema|ABCD00014|USA|desc|autor|3|https://example.org/j.pkg||175\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 1);
    assert(!strcmp(games[0].id, "ABCD00013") && *games[0].url);

    /* 3) Cabecalho na primeira linha e delimitador tab, sem dbformat. */
    remove(dbformat_path);
    file = fopen(path, "wb"); assert(file);
    fputs("contentid\ttype\tname\tdescription\trap\turl\tsize\tchecksum\n"
          "UP0001-ABCD00015_00-0000000000000000\tGames\tJogo F\tdesc\t\thttps://example.org/k.pkg\t175\t\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 1);
    assert(!strcmp(games[0].name, "Jogo F"));

    /* 4) pkgi.txt so com type 0 (desconhecido): aceita em vez de zerar,
          sinalizando no diagnostico. */
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-ABCD00016_00-0000000000000000,0,Jogo G,desc,,https://example.org/l.pkg,175,\n"
          "UP0001-ABCD00017_00-0000000000000000,0,Jogo H,desc,,https://example.org/m.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 2);
    assert(diag.unknown_accepted);

    /* 5) Escala real: pkgi.txt com 3932 linhas, RAP preenchido (descoberta
          sim, fila nao) e duplicados por regiao. */
    file = fopen(path, "wb"); assert(file);
    for (unsigned i = 0; i < 3932; ++i)
        fprintf(file, "UP0001-REAL%05u_00-0000000000000000,1,Jogo Real %05u (USA),desc,"
                      "0123456789abcdef0123456789abcdef,https://example.org/%u.pkg,175,"
                      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n",
                i % 2000, i % 2000, i);
    assert(fclose(file) == 0);
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 2000);
    assert(diag.rows == 3932 && *games[0].url);

    /* 6) Zero jogos com arquivo presente: motivo dominante e exemplo
          mascarado sem URL nem chave. */
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-ABCD00018_00-0000000000000000,2,So DLC,desc,"
          "0123456789abcdef0123456789abcdef,https://example.org/segredo.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 0);
    assert(strstr(diag.reason, "tipo") && diag.rej_type == 1);
    assert(!strstr(diag.sample, "segredo") && !strstr(diag.sample, "0123456789abcdef"));

    /* 7) Vitrine "so jogo que funciona" (foto fisica 0.4.9: primeiros
          cards eram DEMO sem capa): demo/trial/PSX/DLC pelo nome e
          TITLE ID de demo fora; Far Cry/GTA dentro e em destaque;
          instalavel contado; tamanho/regiao mesmo sem fila. */
    assert(pkgi_name_excluded("(DEMO) - Tom Clancy's Ghost Recon"));
    assert(pkgi_name_excluded("(DEMO): Supersonic Acrobatic Rocket-Powered Battle-Cars"));
    assert(pkgi_name_excluded("1942 Joint Strike Demo"));
    assert(pkgi_name_excluded("3 on 3 NHL Arcade (Trial to Full)"));
    assert(pkgi_name_excluded("2Xtreme (PSX)"));
    assert(pkgi_name_excluded("Jogo X - DLC Pack"));
    assert(!pkgi_name_excluded("Far Cry 3"));
    assert(!pkgi_name_excluded("Grand Theft Auto V"));
    assert(!pkgi_name_excluded("Demolition Company"));
    /* Ordem pedida: GTA IV, Far Cry 3, Black Flag na frente. */
    assert(pkgi_highlight_rank("Grand Theft Auto IV") == 0);
    assert(pkgi_highlight_rank("Grand Theft Auto IV") <
           pkgi_highlight_rank("Far Cry 3"));
    assert(pkgi_highlight_rank("Far Cry 3") <
           pkgi_highlight_rank("Assassin's Creed IV: Black Flag"));
    assert(pkgi_highlight_rank("Assassin's Creed IV: Black Flag") <
           pkgi_highlight_rank("Grand Theft Auto V"));
    assert(pkgi_highlight_rank("Far Cry 3") >= 0);
    /* Foto fisica 0.5.1: Blood Dragon tomou o lugar do Black Flag
       casando o prefixo "far cry 3"; agora ele vem depois dos pedidos
       e o Black Flag casa nas variantes reais de catalogo. */
    assert(pkgi_highlight_rank("Far Cry 3 Blood Dragon") >
           pkgi_highlight_rank("Assassin's Creed IV: Black Flag"));
    assert(pkgi_highlight_rank("Far Cry 3 Blood Dragon") >
           pkgi_highlight_rank("Grand Theft Auto V"));
    assert(pkgi_highlight_rank("Far Cry 3 Blood Dragon") >
           pkgi_highlight_rank("Far Cry 3"));
    assert(pkgi_highlight_rank("Assassin's Creed 4: Black Flag") == 2);
    assert(pkgi_highlight_rank("Assassins Creed IV Black Flag") == 2);
    assert(pkgi_highlight_rank("Assassin's Creed Black Flag") == 2);
    assert(pkgi_highlight_rank("Assassin's Creed IV: Black Flag (EUR)") == 2);
    assert(pkgi_highlight_rank("1000 Tiny Claws") == -1);
    assert(pkgi_highlight_rank("Grand Theft Auto: Vice City") == -1);
    file = fopen(path, "wb"); assert(file);
    fputs("EP0001-NPEB90016_00-0000000000000000,1,(DEMO) - Ghost Recon,desc,,https://example.org/demo.pkg,175,\n"
          "UP0001-NPUB90169_00-0000000000000000,1,Supersonic Acrobatic,desc,,https://example.org/demo2.pkg,175,\n"
          "UP0001-BLUS31156_00-0000000000000000,1,Grand Theft Auto V,desc,0123456789abcdef0123456789abcdef,https://example.org/gtav.pkg,18790481920,\n"
          "EP0001-BLES01133_00-0000000000000000,1,Far Cry 3,desc,,https://example.org/fc3.pkg,6442450944,\n"
          "UP0001-NPUB30024_00-0000000000000000,1,1942: Joint Strike,desc,,https://example.org/js.pkg,175,\n",
          file);
    assert(fclose(file) == 0);
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 3);
    assert(diag.rej_filtered == 2);
    assert(diag.installable == 3);
    /* ordem alfabetica do leitor: 1942, Far Cry 3, GTA V */
    assert(!strcmp(games[1].name, "Far Cry 3") && *games[1].url);
    assert(!strcmp(games[2].name, "Grand Theft Auto V") && *games[2].url);
    assert(games[2].bytes == 18790481920ULL);
    assert(!strcmp(games[2].region, "USA") && !strcmp(games[1].region, "EUR"));
    /* Idioma e variantes (0.5.4): PT instalavel vence, outra lingua
       fica retida mas marcada OTHER (a UI nem mostra), licenca sem URL. */
    assert(pkgi_language("Jogo X (Brazil)", "USA") == PKGI_LANG_PT);
    assert(pkgi_language("Jogo X Legendado", "EUR") == PKGI_LANG_PT);
    assert(pkgi_language("Jogo X Espanol", "EUR") == PKGI_LANG_OTHER);
    assert(pkgi_language("Jogo X", "JPN") == PKGI_LANG_OTHER);
    assert(pkgi_language("Jogo X", "USA") == PKGI_LANG_EN);
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-ABCD00021_00-0000000000000000,1,Jogo Y,desc,,https://example.org/y-en.pkg,100,\n"
          "EP0001-ABCD00022_00-0000000000000000,1,Jogo Y (Brazil),desc,,https://example.org/y-pt.pkg,100,\n"
          "EP0001-ABCD00023_00-0000000000000000,1,Jogo Y Espanol,desc,,https://example.org/y-es.pkg,100,\n"
          "UP0001-ABCD00024_00-0000000000000000,1,Jogo Z,desc,required,https://example.org/z.pkg,100,\n",
          file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 2);
    /* dedup escolhe a PT instalavel como representante */
    assert(!strcmp(games[0].id, "ABCD00022") && games[0].lang == PKGI_LANG_PT);
    assert(pkgi_variant_count() == 4);
    unsigned pt = 0, en = 0, other = 0;
    for (unsigned i = 0; i < pkgi_variant_count(); ++i) {
        const PkgiGame *v = pkgi_variant(i);
        if (strcmp(v->key, games[0].key)) continue;
        if (v->lang == PKGI_LANG_PT) ++pt;
        else if (v->lang == PKGI_LANG_EN) ++en;
        else ++other;
    }
    assert(pt == 1 && en == 1 && other == 1);
    /* O metadado de RAP não altera o endereço do pacote. */
    assert(*games[1].url);
    /* Explicit marker wins, empty field and missing/contradictory data do not. */
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-ABCD00031_00-0000000000000000,1,Jogo Livre (USA) - RAP not Required,desc,,https://example.org/free.pkg,175,\n"
          "EP0001-ABCD00032_00-0000000000000000,1,Jogo Livre (EUR),desc,,https://example.org/unknown.pkg,175,\n"
          "UP0001-ABCD00033_00-0000000000000000,1,Jogo Sem Info,desc,,https://example.org/noinfo.pkg,175,\n"
          "UP0001-ABCD00034_00-0000000000000000,1,Jogo Contraditorio - RAP Not Required,desc,required,https://example.org/contradiction.pkg,175,\n"
          "UP0001-ABCD00035_00-0000000000000000,1,Jogo Falta - Missing RAP,desc,,https://example.org/missing.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 4);
    unsigned candidates = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (pkgi_no_rap_candidate(&games[i])) {
            ++candidates;
            assert(!strcmp(games[i].id, "ABCD00031"));
        }
    }
    assert(candidates == 1);
    /* Mixed source, same name across generations, and region duplicates. */
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-TEST01001_00-0000000000000000,1,Example (PSX) - RAP not Required,,,https://example.org/p1.pkg,175,\n"
          "EP0001-TEST01002_00-0000000000000000,1,Example (PS1) (EUR) - RAP not Required,,,https://example.org/p1eu.pkg,175,\n"
          "UP0001-TEST02001_00-0000000000000000,1,Example (PS2) - RAP not Required,,,https://example.org/p2.pkg,175,\n"
          "UP0001-TEST03001_00-0000000000000000,1,Example - RAP not Required,,,https://example.org/p3.pkg,175,\n"
          "UP0001-TEST02002_00-0000000000000000,1,Example (PS2) Demo,,,https://example.org/demo.pkg,175,\n", file);
    assert(fclose(file) == 0);
    char classic[256]; snprintf(classic, sizeof classic, "%s/pkgi_ps2.txt", argv[1]);
    file = fopen(classic, "wb"); assert(file);
    fputs("UP0001-TEST02003_00-0000000000000000,1,Other - RAP not Required,,,https://example.org/other.pkg,175,\n"
          "UP0001-TEST02004_00-0000000000000000,1,Conflict (PS1),,,https://example.org/conflict.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read_diag(argv[1], games, &truncated, &diag) == 4);
    unsigned counts[4] = {0};
    for (unsigned i = 0; i < 4; ++i) {
        assert(pkgi_no_rap_candidate(&games[i]));
        assert(games[i].platform >= 1 && games[i].platform <= 3);
        ++counts[games[i].platform];
    }
    assert(counts[1] == 1 && counts[2] == 2 && counts[3] == 1);
    assert(diag.files & (1u << 3));
    remove(classic);
    remove(path);
    /* 0.6.2: sem marcador no nome, códigos digitais de clássicos
       não devem ser classificados todos como PS3. Nenhum vira candidato. */
    remove(games_path); remove(dbformat_path);
    snprintf(path, sizeof path, "%s/pkgi.txt", argv[1]);
    file = fopen(path, "wb"); assert(file);
    fputs("UP0001-NPUJ12345_00-0000000000000000,1,Exemplo Um,desc,,https://example.org/1.pkg,175,\n"
          "UP0001-NPUD12345_00-0000000000000000,1,Exemplo Dois,desc,,https://example.org/2.pkg,175,\n"
          "UP0001-NPUB12345_00-0000000000000000,1,Exemplo Tres,desc,,https://example.org/3.pkg,175,\n", file);
    assert(fclose(file) == 0);
    assert(pkgi_read(argv[1], games, &truncated) == 3);
    assert(games[0].platform == PKGI_PS1 && games[1].platform == PKGI_PS2 && games[2].platform == PKGI_PS3);
    for (unsigned i=0;i<3;++i) assert(!pkgi_no_rap_candidate(&games[i]));
    remove(path);
    return 0;
}
