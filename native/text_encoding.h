#ifndef BOLADAO_TEXT_ENCODING_H
#define BOLADAO_TEXT_ENCODING_H
#include <stddef.h>
#include <string.h>
#include <stdbool.h>

/* A fonte bitmap do app cobre os códigos 32..255 (Latin-1). As strings da
   UI são UTF-8; esta conversão mapeia cada codepoint U+0000..U+00FF para o
   byte Latin-1 de mesmo valor (Ã=0xC3, õ=0xF5, ç=0xE7...), que é o índice
   do glifo gerado em build/font.h. Codepoints fora do Latin-1 viram '?'
   e sequências inválidas também, sem travar nem estourar o buffer. */
static inline size_t boladao_utf8_to_latin1(char *out, size_t capacity,
                                            const char *utf8)
{
    size_t written = 0;
    if (!capacity) return 0;
    const unsigned char *p = (const unsigned char *)utf8;
    while (*p && written + 1 < capacity) {
        unsigned codepoint;
        size_t length;
        if (*p < 0x80) { codepoint = *p; length = 1; }
        else if ((*p & 0xE0) == 0xC0) { codepoint = *p & 0x1F; length = 2; }
        else if ((*p & 0xF0) == 0xE0) { codepoint = *p & 0x0F; length = 3; }
        else if ((*p & 0xF8) == 0xF0) { codepoint = *p & 0x07; length = 4; }
        else { codepoint = '?'; length = 1; }
        if (length > 1) {
            size_t i = 1;
            for (; i < length; ++i) {
                if ((p[i] & 0xC0) != 0x80) break;
                codepoint = (codepoint << 6) | (p[i] & 0x3F);
            }
            if (i < length) { codepoint = '?'; length = 1; }
        }
        if (codepoint < 32 || codepoint == 127) codepoint = ' ';
        out[written++] = (char)(codepoint <= 0xFF ? codepoint : '?');
        p += length;
    }
    out[written] = 0;
    return written;
}

/* Copia no máximo max_chars codepoints UTF-8 sem cortar uma sequência no
   meio (um corte cru gerava glifo quebrado no fim dos cartões). */
static inline size_t boladao_truncate_utf8(char *out, size_t capacity,
                                           const char *utf8, size_t max_chars)
{
    size_t written = 0, chars = 0;
    if (!capacity) return 0;
    const unsigned char *p = (const unsigned char *)utf8;
    while (*p && chars < max_chars) {
        size_t length = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 :
                        (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 1;
        for (size_t i = 1; i < length; ++i)
            if ((p[i] & 0xC0) != 0x80) { length = 1; break; }
        if (written + length + 1 > capacity) break;
        for (size_t i = 0; i < length && p[i]; ++i) out[written++] = (char)p[i];
        p += length;
        ++chars;
    }
    out[written] = 0;
    return written;
}

/* Largura real na TV: label() usa SetFontSize(size*2/3, size) e a
   libfont avanca sx por caractere. QA de layout usa esta conta para
   garantir que nenhum texto sai da caixa. */
static inline unsigned boladao_font_advance(int size)
{
    const unsigned width = size > 0 ? (unsigned)(size * 2 / 3) : 0;
    return width < 8 ? 8 : width;
}
static inline unsigned boladao_text_width(unsigned chars, int size)
{
    return chars * boladao_font_advance(size);
}
static inline bool boladao_text_fits(unsigned chars, int size,
                                     unsigned box_px)
{
    return boladao_text_width(chars, size) <= box_px;
}

/* Como boladao_truncate_utf8, mas com reticencias elegantes quando o
   nome nao cabe: "Assassin's Creed IV: Black..." em vez de corte seco
   ou texto vazando do card. */
static inline size_t boladao_fit_text(char *out, size_t capacity,
                                      const char *utf8, size_t max_chars)
{
    size_t total = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; ++p)
        if ((*p & 0xC0) != 0x80) ++total;
    if (total <= max_chars)
        return boladao_truncate_utf8(out, capacity, utf8, max_chars);
    if (max_chars <= 3)
        return boladao_truncate_utf8(out, capacity, utf8, max_chars);
    size_t written = boladao_truncate_utf8(out, capacity, utf8,
                                            max_chars - 3);
    while (written && (out[written - 1] == ' ' || out[written - 1] == ':'))
        out[--written] = 0;
    for (unsigned i = 0; i < 3 && written + 1 < capacity; ++i)
        out[written++] = '.';
    out[written] = 0;
    return written;
}
#endif

/* Nome COMPLETO sempre (pedido fisico 0.5.4: nada de "Assassin's
   Creed 4..."). Quebra o nome em ate max_lines linhas de no maximo
   max_chars codepoints, por palavras; palavra maior que a linha e
   partida entre linhas (sem reticencias, sem perder letra). Retorna
   o numero de linhas; se nao couber, retorna 0 e o chamador reduz a
   fonte (mais chars por linha) e tenta de novo. */
#define BOLADAO_NAME_LINES 3
static inline unsigned boladao_wrap_name(const char *utf8, size_t max_chars,
                                         unsigned max_lines,
                                         char lines[BOLADAO_NAME_LINES][128])
{
    if (!utf8 || !max_chars || !max_lines ||
        max_lines > BOLADAO_NAME_LINES)
        return 0;
    for (unsigned i = 0; i < BOLADAO_NAME_LINES; ++i) lines[i][0] = 0;
    unsigned line = 0;
    size_t used = 0; /* codepoints na linha atual */
    const unsigned char *p = (const unsigned char *)utf8;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const unsigned char *end = p;
        size_t word = 0;
        while (*end && *end != ' ') {
            if ((*end & 0xC0) != 0x80) ++word;
            ++end;
        }
        if (used && used + 1 + word > max_chars) {
            if (++line >= max_lines) return 0;
            used = 0;
        }
        if (used) {
            size_t n = strlen(lines[line]);
            lines[line][n] = ' ';
            lines[line][n + 1] = 0;
            ++used;
        }
        /* Copia a palavra, partindo entre linhas se ela for maior
           que uma linha inteira. */
        while (p < end) {
            if (used >= max_chars) {
                if (++line >= max_lines) return 0;
                used = 0;
            }
            size_t room = max_chars - used;
            size_t take = word < room ? word : room;
            char chunk[128];
            boladao_truncate_utf8(chunk, sizeof chunk, (const char *)p, take);
            size_t n = strlen(lines[line]);
            size_t cn = strlen(chunk);
            if (!cn || p + cn > end || n + cn + 1 > sizeof lines[line]) return 0;
            memcpy(lines[line] + n, chunk, cn + 1);
            p += cn;
            word -= take;
            used += take;
        }
    }
    return line + 1;
}

/* Escolhe o maior tamanho de fonte (dentre os dados) em que o nome
   inteiro cabe em max_lines linhas dentro de box_px. 0 = nao coube
   nem no menor (nao deve acontecer com os tamanhos da UI). */
static inline int boladao_name_font(const char *utf8, unsigned box_px,
                                    unsigned max_lines,
                                    const int *sizes, unsigned count,
                                    char lines[BOLADAO_NAME_LINES][128],
                                    unsigned *line_count)
{
    for (unsigned i = 0; i < count; ++i) {
        const unsigned advance = boladao_font_advance(sizes[i]);
        if (!advance) continue;
        const unsigned chars = box_px / advance;
        if (!chars) continue;
        const unsigned n = boladao_wrap_name(utf8, chars, max_lines, lines);
        if (n) {
            if (line_count) *line_count = n;
            return sizes[i];
        }
    }
    if (line_count) *line_count = 0;
    return 0;
}
