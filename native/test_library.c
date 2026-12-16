#include "library.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Library result;

int main(int argc, char **argv)
{
    assert(argc >= 3);
    assert(library_https("https://example.org/path/file"));
    assert(!library_https("http://example.org/path/file"));
    assert(!library_https("https://example.org@elsewhere.org/path"));
    assert(!library_https("https://example.org/path#fragment"));
    for (int i = 2; i < argc; ++i) assert(library_read(argv[i], &result));

    const char *row = "jogo\tABCD12345\tJogo\thttps://example.org/jogo.pkg\t128\tEUR\n";
    FILE *file = fopen(argv[1], "wb");
    assert(file);
    fputs("BOLADAO1\tPessoal\r\n", file);
    fputs(row, file);
    assert(fclose(file) == 0);
    assert(library_read(argv[1], &result));
    assert(result.count == 1 && !strcmp(result.name, "Pessoal"));
    assert(!strcmp(result.items[0].region, "EUR") && result.items[0].size == 128);

    file = fopen(argv[1], "ab");
    assert(file);
    fputs(row, file);
    assert(fclose(file) == 0);
    assert(library_read(argv[1], &result) && result.count == 1);
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("BOLADAO1\tPessoal\n", file);
    fputs("teste\tABCD12345\tJogo\thttps://example.org/jogo.pkg\t900000000000\tEUR\n", file);
    assert(fclose(file) == 0);
    assert(!library_read(argv[1], &result));
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("BOLADAO1,\"Pessoal, CSV\"\njogo,ABCD12345,\"Jogo \"\"B\"\"\",https://example.org/jogo.pkg,128,EUR\n", file);
    assert(fclose(file) == 0);
    assert(library_read(argv[1], &result) && !strcmp(result.items[0].name, "Jogo \"B\""));
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("{\"library\":\"JSON\",\"items\":[{\"id\":\"jogo\",\"title_id\":\"ABCD12345\",\"name\":\"Jogo \\u00e9\",\"download_url\":\"https://example.org/jogo.pkg\",\"download_size_bytes\": 128,\"metadata\":[{},null]}]}", file);
    assert(fclose(file) == 0);
    assert(library_read(argv[1], &result) && result.items[0].size == 128);
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("BOLADAO1\tCapacidade\n", file);
    for (unsigned i = 0; i < LIBRARY_LIMIT; ++i)
        fprintf(file, "jogo%u\tTEST%05u\tJogo\thttps://example.org/jogo.pkg\t128\tALL\n", i, i);
    assert(fclose(file) == 0);
    assert(library_read(argv[1], &result) && result.count == LIBRARY_LIMIT);
    /* Escalas sinteticas: acima de LIBRARY_LIMIT (512) a leitura mantem
       os primeiros 512 em vez de descartar a fonte inteira. */
    const unsigned scales[] = {100, 1000, 5000, 10000};
    for (unsigned scale = 0; scale < sizeof scales / sizeof *scales; ++scale) {
        file = fopen(argv[1], "wb");
        assert(file);
        fputs("BOLADAO1\tEscala\n", file);
        for (unsigned i = 0; i < scales[scale]; ++i)
            fprintf(file, "j%u\tTEST%05u\tJ\thttps://e.org/x\t128\tALL\n", i, i);
        assert(fclose(file) == 0);
        const unsigned expected = scales[scale] < LIBRARY_LIMIT ? scales[scale] : LIBRARY_LIMIT;
        assert(library_read(argv[1], &result) && result.count == expected);
    }
    /* Ausente e corrompido falham limpo, sem travar. */
    assert(remove(argv[1]) == 0);
    assert(!library_read(argv[1], &result));
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("isto nao e uma biblioteca\n", file);
    assert(fclose(file) == 0);
    assert(!library_read(argv[1], &result));
    assert(remove(argv[1]) == 0);
}
