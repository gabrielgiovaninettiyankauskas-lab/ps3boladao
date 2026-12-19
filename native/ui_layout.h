#ifndef BOLADAO_UI_LAYOUT_H
#define BOLADAO_UI_LAYOUT_H
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

/* Widths are integer pen advances as in tiny3d/libfont DrawString.
   The caller converts to single-byte display glyphs before line breaking. */
enum { UI_LINE = 256, UI_LINES = 3, UI_COVERS = 5 };
static inline unsigned ui_advance(unsigned sx, const unsigned char *table, unsigned char ch)
{
    return sx * table[ch < 32 ? 0 : ch - 32] / 24;
}
static inline unsigned ui_width(unsigned sx, const unsigned char *table, const char *s)
{
    unsigned width = 0;
    for (; *s; ++s) width += ui_advance(sx,table,(unsigned char)*s);
    return width;
}
static inline unsigned ui_lines(const char *s, unsigned sx, const unsigned char *table,
                                unsigned pixels, unsigned limit, bool shorten,
                                char out[UI_LINES][UI_LINE])
{
    if (!limit || limit > UI_LINES || !pixels) return 0;
    unsigned row=0;
    while (*s && row<limit) {
        while (*s==' ') ++s;
        if (!*s) break;
        unsigned width=0, n=0, split=0;
        while (s[n] && n<UI_LINE-1) {
            const unsigned step=ui_advance(sx,table,(unsigned char)s[n]);
            if (step>pixels-width) break;
            width+=step;
            if (s[n]==' ') split=n;
            ++n;
        }
        if (!n) return 0;
        if (s[n] && row+1==limit && shorten) {
            const unsigned dots=3*ui_advance(sx,table,'.');
            while (n && (width+dots>pixels || n+4>UI_LINE || s[n-1]==' '))
                width-=ui_advance(sx,table,(unsigned char)s[--n]);
            if (dots>pixels) return 0;
            memcpy(out[row],s,n);
            memcpy(out[row]+n,"...",4);
            return row+1;
        }
        if (s[n] && s[n]!=' ' && split) n=split;
        memcpy(out[row],s,n);
        out[row++][n]=0;
        s+=n;
        while (*s==' ') ++s;
    }
    return *s ? 0 : row;
}

static inline unsigned ui_percent(uint64_t bytes,uint64_t total)
{
    /* PS3 packages have an upper bound of 64 GiB. */
    if (!total) return 0;
    return bytes>=total ? 100 : (unsigned)(bytes*100/total);
}
static inline void ui_eta(char *out, size_t cap, uint64_t total, uint64_t bytes, unsigned speed)
{
    if (!speed || !total || bytes>=total) { snprintf(out,cap,"--"); return; }
    uint64_t left=total-bytes, seconds=left/speed+(left%speed!=0);
    if (seconds>=86400)
        snprintf(out,cap,"%" PRIu64 " d %02u h", seconds/86400,(unsigned)(seconds/3600%24));
    else if (seconds>=3600)
        snprintf(out,cap,"%u h %02u min",(unsigned)(seconds/3600),(unsigned)(seconds/60%60));
    else if (seconds>=60)
        snprintf(out,cap,"%u min %02u s",(unsigned)(seconds/60),(unsigned)(seconds%60));
    else snprintf(out,cap,"%u s",(unsigned)seconds);
}
static inline unsigned ui_step(unsigned at, unsigned count, int delta)
{
    if (!count) return 0;
    if (at>=count) at=count-1;
    if (delta<0 && at) --at;
    else if (delta>0 && at+1<count) ++at;
    return at;
}
#endif
