#include "ui_layout.h"
#include "text_encoding.h"
#include "artwork.h"
#include <assert.h>
int main(void)
{
    unsigned char table[224];
    memset(table,24,sizeof table);
    table['i'-32]=6;
    table[' '-32]=9;
    char lines[UI_LINES][UI_LINE],display[UI_LINE],eta[40];
    assert(ui_width(12,table,"iiii")==12);
    assert(ui_lines("iiii WWW",12,table,36,2,false,lines)==2);
    assert(!strcmp(lines[0],"iiii") && !strcmp(lines[1],"WWW"));
    assert(!ui_lines("WWWWWWW",12,table,36,2,false,lines));
    assert(ui_lines("WWWWWWW",12,table,36,2,true,lines)==2);
    assert(!strcmp(lines[1],"..."));
    boladao_utf8_to_latin1(display,sizeof display,"Ação em português");
    assert(ui_lines(display,11,table,80,3,false,lines));
    memset(display,'W',sizeof display-1);display[sizeof display-1]=0;
    for (int size=11;size<=32;++size) for (int width=40;width<=764;width+=7) {
        unsigned sx=boladao_font_advance(size);
        unsigned n=ui_lines(display,sx,table,width,2,true,lines);
        assert(n<=2);
        for (unsigned i=0;i<n;++i) assert(ui_width(sx,table,lines[i])<=(unsigned)width);
    }
    assert(ui_step(0,0,1)==0 && ui_step(9,10,1)==9 && ui_step(3,10,-1)==2);
    assert(ui_percent(1,0)==0 && ui_percent(5,9)==55 && ui_percent(110,100)==100);
    assert(ui_percent(32ULL<<30,64ULL<<30)==50);
    ui_eta(eta,sizeof eta,10,0,0); assert(!strcmp(eta,"--"));
    ui_eta(eta,sizeof eta,10,9,2); assert(!strcmp(eta,"1 s"));
    ui_eta(eta,sizeof eta,4800,0,2); assert(!strcmp(eta,"40 min 00 s"));
    ui_eta(eta,sizeof eta,3660,0,1); assert(!strcmp(eta,"1 h 01 min"));
    ui_eta(eta,sizeof eta,86400,0,1); assert(!strcmp(eta,"1 d 00 h"));
    assert(UI_COVERS==5 && UI_COVERS*COVER_BYTES==737280);
    puts("UI: proportional wrapping, accents, 64 GiB, ETA, focus and cover budget OK");
}
