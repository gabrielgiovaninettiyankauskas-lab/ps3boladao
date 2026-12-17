#include "artwork.h"
#include <cell/codec/jpgdec.h>
#include <cell/sysmodule.h>
#include <png.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <sys/stat.h>

static void resize(unsigned char *tile, const unsigned char *rgba,
                   unsigned width, unsigned height, size_t stride)
{
    unsigned w = COVER_WIDTH, h = COVER_HEIGHT;
    if (width * h > height * w) h = height * w / width;
    else w = width * h / height;
    if (!w) w = 1;
    if (!h) h = 1;
    memset(tile, 0, COVER_BYTES);
    /* Bilinear: a capa leve (160px) ampliada para o tile nao vira
       blocos; custo unico por capa, fora do caminho da navegacao. */
    for (unsigned y = 0; y < h; ++y) {
        const float raw_sy = (y + 0.5f) * height / h - 0.5f;
        const float sy = raw_sy < 0 ? 0 : raw_sy;
        int y0 = (int)sy;
        const float fy = sy - y0;
        if (y0 < 0) y0 = 0;
        const unsigned y1 = y0 + 1 < (int)height ? (unsigned)(y0 + 1) : height - 1;
        for (unsigned x = 0; x < w; ++x) {
            const float raw_sx = (x + 0.5f) * width / w - 0.5f;
            const float sx = raw_sx < 0 ? 0 : raw_sx;
            int x0 = (int)sx;
            const float fx = sx - x0;
            if (x0 < 0) x0 = 0;
            const unsigned x1 = x0 + 1 < (int)width ? (unsigned)(x0 + 1) : width - 1;
            const unsigned char *p00 = rgba + (size_t)y0 * stride + x0 * 4;
            const unsigned char *p10 = rgba + (size_t)y0 * stride + x1 * 4;
            const unsigned char *p01 = rgba + (size_t)y1 * stride + x0 * 4;
            const unsigned char *p11 = rgba + (size_t)y1 * stride + x1 * 4;
            unsigned char *out = tile + ((y + (COVER_HEIGHT - h) / 2) * COVER_WIDTH +
                x + (COVER_WIDTH - w) / 2) * 4;
            for (unsigned c = 0; c < 4; ++c) {
                const float top = p00[c] * (1 - fx) + p10[c] * fx;
                const float bottom = p01[c] * (1 - fx) + p11[c] * fx;
                const float value = top * (1 - fy) + bottom * fy;
                out[c == 3 ? 0 : c + 1] =
                    (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
            }
        }
    }
}

bool artwork_png(const char *path, unsigned char tile[COVER_BYTES])
{
    struct stat info;
    if (stat(path, &info) || !S_ISREG(info.st_mode) || info.st_size <= 0 || info.st_size > 512 * 1024)
        return false;
    png_image img = {.version = PNG_IMAGE_VERSION};
    if (!png_image_begin_read_from_file(&img, path)) return false;
    bool ok = false;
    if (img.width && img.height && img.width <= 512 && img.height <= 512) {
        img.format = PNG_FORMAT_RGBA;
        unsigned char *rgba = malloc(PNG_IMAGE_SIZE(img));
        if (rgba && png_image_finish_read(&img, NULL, rgba, 0, NULL)) {
            resize(tile, rgba, img.width, img.height, img.width * 4);
            ok = true;
        }
        free(rgba);
    }
    png_image_free(&img);
    return ok;
}

static void *decoder_alloc(uint32_t size, void *context) { (void)context; return memalign(16, size); }
static int32_t decoder_free(void *address, void *context) { (void)context; free(address); return 0; }

bool artwork_jpeg(const char *path, unsigned char tile[COVER_BYTES])
{
    if (cellSysmoduleLoadModule(CELL_SYSMODULE_JPGDEC) != 0) return false;
    bool ok = false;
    CellJpgDecMainHandle main = 0;
    CellJpgDecSubHandle stream = 0;
    CellJpgDecThreadInParam thread = {.spuThreadEnable = CELL_JPGDEC_SPU_THREAD_DISABLE,
        .ppuThreadPriority = 512, .spuThreadPriority = 200,
        .cbCtrlMallocFunc = decoder_alloc, .cbCtrlFreeFunc = decoder_free};
    CellJpgDecThreadOutParam thread_out = {0};
    if (cellJpgDecCreate(&main, &thread, &thread_out) != 0) goto unload;
    CellJpgDecSrc source = {.srcSelect = CELL_JPGDEC_FILE, .fileName = path,
        .spuThreadEnable = CELL_JPGDEC_SPU_THREAD_DISABLE};
    CellJpgDecOpnInfo opened = {0};
    if (cellJpgDecOpen(main, &stream, &source, &opened) != 0) goto destroy;
    CellJpgDecInfo header = {0};
    if (cellJpgDecReadHeader(main, stream, &header) != 0 || !header.imageWidth ||
        !header.imageHeight || header.imageWidth > 2048 || header.imageHeight > 2048) goto close;
    CellJpgDecInParam in = {.method = CELL_JPGDEC_FAST, .outputMode = CELL_JPGDEC_TOP_TO_BOTTOM,
        .outputColorSpace = CELL_JPG_RGBA, .downScale = 1, /* capa leve ja e pequena; /2 borrava */ .outputColorAlpha = 255};
    CellJpgDecOutParam out = {0};
    if (cellJpgDecSetParameter(main, stream, &in, &out) != 0 || !out.outputWidth ||
        !out.outputHeight || out.outputWidth > 1024 || out.outputHeight > 1024 ||
        out.outputWidthByte < out.outputWidth * 4 || out.outputWidthByte > 8192) goto close;
    unsigned char *rgba = memalign(16, (size_t)out.outputWidthByte * out.outputHeight);
    if (!rgba) goto close;
    CellJpgDecDataCtrlParam control = {.outputBytesPerLine = out.outputWidthByte};
    CellJpgDecDataOutInfo decoded = {0};
    if (cellJpgDecDecodeData(main, stream, rgba, &control, &decoded) == 0 &&
        decoded.status == CELL_JPGDEC_DEC_STATUS_FINISH) {
        resize(tile, rgba, out.outputWidth, out.outputHeight, (size_t)out.outputWidthByte);
        ok = true;
    }
    free(rgba);
close:
    cellJpgDecClose(main, stream);
destroy:
    cellJpgDecDestroy(main);
unload:
    cellSysmoduleUnloadModule(CELL_SYSMODULE_JPGDEC);
    return ok;
}
