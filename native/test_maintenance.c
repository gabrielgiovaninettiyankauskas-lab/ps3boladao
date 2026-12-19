#ifndef BOL_TEST
#error Compile only in an isolated test directory with -DBOL_TEST
#endif
#include "maintenance.h"
#include "background.h"
#include <assert.h>
#include <stdlib.h>
#include <dirent.h>
static uint64_t available=64ULL<<30;
static bool cancel_now;
bool storage_free(uint64_t *out) { *out=available; return true; }
bool installation_slot_free(const Game *g) { return !strcmp(g->title_id,"NPUB12345"); }
static bool cancelled(void) {return cancel_now;}
bool maintenance_stat(const char *file,uint64_t *bytes,uint64_t *modified) {
    struct stat st;
    if (lstat(file,&st) || !S_ISREG(st.st_mode)) return false;
    *bytes=st.st_size; *modified=st.st_mtime;
    return true;
}
static void put(const char *path,const void *data,size_t n) {
    FILE *f=fopen(path,"wb"); assert(f && fwrite(data,1,n,f)==n && !fclose(f));
}
static void pack(unsigned char *dst,uint64_t n) {
    for (int i=7;i>=0;--i) { dst[i]=(unsigned char)n; n>>=8; }
}
static void header(unsigned char *data,uint64_t n) {
    memcpy(data,"\x7fPKG",4);
    pack(data+24,n);pack(data+32,128);pack(data+40,n-128);
    memcpy(data+48,"UP0001-NPUB12345_00-TEST123456789012",36);
}
static unsigned num(const unsigned char *p) {
    return p[0]*16777216u+p[1]*65536u+p[2]*256u+p[3];
}
int main(void) {
    char tmp[]="/tmp/boladao-test-XXXXXX";
    assert(mkdtemp(tmp) && chdir(tmp)==0);
    assert(!mkdir(APP_DATA,0700) && !mkdir(APP_DOWNLOADS,0700) && !mkdir(PACKAGES,0700) && !mkdir("task",0700));
    put("favorites.tmp","NPUB12345\n",10);
    assert(state_replace("favorites.tmp","favorites.txt","favorites.bak"));
    put("favorites.tmp","",0);
    assert(state_replace("favorites.tmp","favorites.txt","favorites.bak"));
    FILE *f=state_read("favorites.txt","favorites.bak");assert(f && fgetc(f)==EOF);fclose(f);
    assert(!unlink("favorites.txt"));
    f=state_read("favorites.txt","favorites.bak");assert(f && fgetc(f)=='N');fclose(f);
    assert(!state_replace("not-there","favorites.txt","favorites.bak"));
    bool partial;
    assert(!clean_name(CLEAN_XMB,"../game/foo.pkg",&partial));
    assert(!clean_name(CLEAN_LOCAL,"favorites.txt",&partial));
    assert(!clean_name(CLEAN_XMB,"USRDIR",&partial));
    assert(!clean_name(CLEAN_GAME,"Title.pkg",&partial));
    assert(!clean_name(CLEAN_LOCAL,"pkgi-npub12345.resume",&partial));
    unsigned char pkg[256]={0};
    header(pkg,sizeof pkg);
    CleanFile save;
    put(PACKAGES "/Teste.pkg",pkg,sizeof pkg);
    put(APP_DOWNLOADS "/pkgi-npub12345.pkg",pkg,sizeof pkg);
    put(APP_DOWNLOADS "/pkgi-npub12345.part",pkg,80);
    assert(clean_inspect(CLEAN_XMB,"Teste.pkg",&save));
    assert(!clean_remove(&save,false,false) && !clean_remove(&save,true,true));
    pkg[5]=1;put(PACKAGES "/Teste.pkg",pkg,sizeof pkg);
    assert(!clean_remove(&save,true,false));
    assert(clean_inspect(CLEAN_XMB,"Teste.pkg",&save) && clean_remove(&save,true,false));
    assert(clean_inspect(CLEAN_LOCAL,"pkgi-npub12345.pkg",&save));
    assert(clean_inspect(CLEAN_LOCAL,"pkgi-npub12345.part",&save) && clean_remove(&save,true,false));
    assert(!clean_inspect(CLEAN_LOCAL,"pkgi-npub12345.part",&save));
    assert(clean_inspect(CLEAN_LOCAL,"pkgi-npub12345.pkg",&save) && clean_remove(&save,true,false));
    puts("State: last favorite, backup recovery; cleanup: confirmation, reserved file, traversal, stale selection, separate files OK");
    uint64_t n=(5ULL<<30)+17;
    header(pkg,n);
    Game g={.name="Teste de fila",.title_id="NPUB12345",.url="https://zeus.dl.playstation.net/cdn/test.pkg",.expected_size=n};
    Game bad=g;bad.url="https://zeus.dl.playstation.net.example.org/cdn/test.pkg";assert(!bg_eligible(&bad));
    bad.url="https://zeus.dl.playstation.net/cdn/test.xml"; assert(!bg_eligible(&bad));
    assert(bg_publish(&g,pkg,40,n,cancelled)==17);
    assert(bg_publish(&g,pkg,96,n+1,cancelled)==17);
    pkg[55]='A';assert(bg_publish(&g,pkg,96,n,cancelled)==17);pkg[55]='N';
    available=100;assert(bg_publish(&g,pkg,96,n,cancelled)==4);available=64ULL<<30;
    cancel_now=true;assert(bg_publish(&g,pkg,96,n,cancelled)!=0);cancel_now=false;
    assert(bg_publish(&g,pkg,96,n,cancelled)==27 && !bg_pending(g.title_id));
    put("ICON0.PNG","\211PNG\r\n\032\n",8);
    assert(!bg_publish(&g,pkg,96,n,cancelled) && bg_pending(g.title_id));
    assert(bg_publish(&g,pkg,96,n,cancelled)==26);
    DIR *dir=opendir("task");assert(dir);
    struct dirent *e;char path[100]={0};
    while ((e=readdir(dir))) if(e->d_name[0]!='.') snprintf(path,sizeof path,"task/%.8s",e->d_name);
    closedir(dir);assert(*path && !chdir(path));
    uint64_t size,stamp;
    assert(maintenance_stat("UP0001-NPUB12345_00-TEST123456789012.pkg",&size,&stamp) && size==n);
    f=fopen("d0.pdb","rb");assert(f);
    unsigned char data[2048];size_t used=fread(data,1,sizeof data,f);fclose(f);
    assert(used>267 && !num(data));
    size_t pos=4;unsigned checks=0;
    while (pos<used) {
        assert(pos+12<=used);
        unsigned k=num(data+pos),len=num(data+pos+4);
        assert(len==num(data+pos+8) && len && len<=used-pos-12);
        pos+=12;
        if (k==0xce) { assert(len==8 && pkg_uint64(data+pos)==n); checks|=1; }
        if (k==0xd0) { assert(len==8 && !pkg_uint64(data+pos)); checks|=2; }
        if (k==0xca) { assert(len==strlen(g.url)+1 && !memcmp(data+pos,g.url,len)); checks|=4; }
        if (k==0xd9) { assert(len==37 && !memcmp(data+pos,pkg+48,37)); checks|=8; }
        if (k==0xcb) { assert(len==41 && !memcmp(data+pos,"UP0001-NPUB12345_00-TEST123456789012.pkg",41)); checks|=16; }
        pos+=len;
    }
    assert(checks==31 && pos==used);
    assert(!unlink("UP0001-NPUB12345_00-TEST123456789012.pkg"));
    puts("Background task: host, XML, header, ID, length, disk space, cancel, rollback, duplicate, 64-bit PDB fields OK");
}
