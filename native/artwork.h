#ifndef BOLADAO_ARTWORK_H
#define BOLADAO_ARTWORK_H
#include <stdbool.h>
enum { COVER_WIDTH = 160, COVER_HEIGHT = 88, COVER_BYTES = COVER_WIDTH * COVER_HEIGHT * 4 };
bool artwork_png(const char *path, unsigned char tile[COVER_BYTES]);
bool artwork_jpeg(const char *path, unsigned char tile[COVER_BYTES]);
#endif
