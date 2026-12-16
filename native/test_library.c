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
    assert(!library_read(argv[1], &result));
    file = fopen(argv[1], "wb");
    assert(file);
    fputs("BOLADAO1\tPessoal\n", file);
    fputs("teste\tABCD12345\tJogo\thttps://example.org/jogo.pkg\t900000000000\tEUR\n", file);
    assert(fclose(file) == 0);
    assert(!library_read(argv[1], &result));
    assert(remove(argv[1]) == 0);
}
