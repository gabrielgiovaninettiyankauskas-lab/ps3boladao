#ifndef BOLADAO_ARTWORK_H
#define BOLADAO_ARTWORK_H
#include <stdbool.h>
/* 0.5.4: tile maior (256x144) para a capa nao ficar borrada no
   cartao/ficha; continua leve (1 busca por vez, 3 visiveis). */
enum { COVER_WIDTH = 256, COVER_HEIGHT = 144, COVER_BYTES = COVER_WIDTH * COVER_HEIGHT * 4 };
bool artwork_png(const char *path, unsigned char tile[COVER_BYTES]);
bool artwork_jpeg(const char *path, unsigned char tile[COVER_BYTES]);
#endif
