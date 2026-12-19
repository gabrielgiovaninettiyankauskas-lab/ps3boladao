#include "background.h"
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#ifndef BOL_TEST
#include <cell/cell_fs.h>
#define BG_ROOT "/dev_hdd0/vsh/task"
#define BG_ICON "/dev_hdd0/game/BOLD00001/ICON0.PNG"
#else
#define BG_ROOT "./task"
#define BG_ICON "./ICON0.PNG"
#endif

/* Project Database records in PS3 byte order, compatible with the single-PKG
   layout in bucanero/pkgi-ps3 source/pkgi_download.c and include/pdb_data.h. */
static bool be32(FILE *f,uint32_t v)
{
    unsigned char b[4]={v>>24,v>>16,v>>8,v};
    return fwrite(b,1,4,f)==4;
}
static bool record(FILE *f,unsigned key,unsigned size)
{
    return be32(f,key) && be32(f,size) && be32(f,size);
}
static bool word(FILE *f,unsigned key,unsigned v)
{
    return record(f,key,4) && be32(f,v);
}
static bool flag(FILE *f,unsigned key,unsigned v)
{
    return record(f,key,1) && fputc((int)v,f)!=EOF;
}
static bool field(FILE *f,unsigned key,const char *s)
{
    unsigned n=(unsigned)strlen(s)+1;
    return record(f,key,n) && fwrite(s,1,n,f)==n;
}
static bool pdb(FILE *f,const Game *game,const char *cid,const char *filename,
                const char *icon,uint64_t bytes)
{
    char title[144],date[64];
    time_t t=time(NULL);
    struct tm tm;
    if (!gmtime_r(&t,&tm) || !strftime(date,sizeof date,"%a, %d %b %Y %H:%M:%S GMT",&tm)) return false;
    snprintf(title,sizeof title,"Download | %.99s",game->name);
    for(char *p=title;*p;++p) if ((unsigned char)*p<32) *p=' ';
    return be32(f,0) && word(f,0x64,0) && word(f,0x65,1) && flag(f,0x66,0) &&
        word(f,0x6b,3) && word(f,0x68,0x80023e1a) && word(f,0x6c,0) &&
        word(f,0xf8,0x9dc0d364) && field(f,0xf9,"\003in memory of Leon and Luna <3\003") &&
        record(f,0xd0,8) && be32(f,0) && be32(f,0) &&
        record(f,0xce,8) && be32(f,bytes>>32) && be32(f,(uint32_t)bytes) &&
        field(f,0xcb,filename) && field(f,0xcc,date) && field(f,0xca,game->url) &&
        field(f,0x6a,icon) && field(f,0x69,title) && field(f,0xd9,cid) &&
        word(f,0xf0,5) && flag(f,0xf1,1) && flag(f,0xf2,0) && word(f,0xf4,0x1962) &&
        flag(f,0xda,1) && flag(f,0xcd,0) && flag(f,0xec,1) && flag(f,0xfc,0);
}
static bool copy_icon(FILE *out)
{
    FILE *in=fopen(BG_ICON,"rb");
    if (!in) return false;
    unsigned char data[4096];
    size_t n,total=0;
    bool ok=true;
    while ((n=fread(data,1,sizeof data,in))) {
        if ((!total && (n<8 || memcmp(data,"\211PNG\r\n\032\n",8))) ||
            total+n>1024*1024 || fwrite(data,1,n,out)!=n) { ok=false; break; }
        total+=n;
    }
    ok=ok && total && !ferror(in);
    fclose(in);
    return ok;
}
static void task_path(char path[80],const char *id)
{
    uint32_t hash=0;
    for (unsigned i=0;i<9;++i) hash=hash*31+(unsigned char)id[i];
    snprintf(path,80,BG_ROOT "/%08u",12000000u+hash%1000000u);
}
bool bg_pending(const char *id)
{
    if (!id || strlen(id)!=9) return false;
    char path[80];struct stat st;
    task_path(path,id);
    return !stat(path,&st);
}
static bool absent(const char *path)
{
    struct stat st;
    return stat(path,&st)!=0 && errno==ENOENT;
}
static bool task_free(const char *filename)
{
    DIR *dir=opendir(BG_ROOT);
    if (!dir) return false;
    bool ok=true;
    struct dirent *e;
    for (;;) {
        errno=0;
        e=readdir(dir);
        if (!e) { ok=errno==0; break; }
        size_t n=strlen(e->d_name);
        if (!n || n>10 || strspn(e->d_name,"0123456789")!=n) continue;
        char path[160];
        snprintf(path,sizeof path,BG_ROOT "/%.10s/%.40s",e->d_name,filename);
        if (!absent(path)) { ok=false; break; }
    }
    closedir(dir);
    return ok;
}
static bool reserve_pkg(const char *path,uint64_t bytes)
{
    int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0644);
    if (fd<0) return false;
    bool ok=write(fd,"BOLADAO ",8)==8;
    if (close(fd) || !ok) return false;
#ifdef BOL_TEST
    if (truncate(path,(off_t)bytes)) return false;
#else
    if (cellFsTruncate(path,bytes)) return false;
#endif
    uint64_t size,modified;
    return maintenance_stat(path,&size,&modified) && size==bytes;
}
int bg_publish(const Game *game,const unsigned char *header,size_t count,uint64_t bytes,
               bool (*cancelled)(void))
{
    if (!bg_eligible(game) || !header || !pkg_checked_size(header,count,bytes,game->expected_size,game->title_id))
        return 17;
    char cid[37]={0},filename[42],dest[80],icon[112],file[160];
    memcpy(cid,header+48,36);
    if (header[84] || strlen(cid)!=36 || cid[19]!='-' ||
        strspn(cid,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=36) return 17;
    snprintf(filename,sizeof filename,"%s.pkg",cid);
    task_path(dest,game->title_id);
    if (!absent(dest) || !task_free(filename)) return 26;
    uint64_t available;
    if (!storage_free(&available)) return 10;
    if (available<pkg_space_needed(bytes,0)) return 4;
    if (cancelled() || !installation_slot_free(game)) return 20;
    /* Only create private staging files. Publish the entire finished directory
       in one same-volume rename. Never edit or delete another XMB task. */
    const char *stage=APP_DATA "/bg-pending";
    if (mkdir(stage,0775)) return 27;
    snprintf(file,sizeof file,"%s/%s",stage,filename);
    snprintf(icon,sizeof icon,"%s/ICON_FILE",dest);
    const char *art=APP_DATA "/bg-pending/ICON_FILE",*data=APP_DATA "/bg-pending/d0.pdb";
    FILE *out=fopen(art,"wb");
    bool ok=out && copy_icon(out);
    if (out && fclose(out)) ok=false;
    if (ok && !cancelled()) ok=reserve_pkg(file,bytes);
    else ok=false;
    if (ok) {
        out=fopen(data,"wb");
        ok=out && pdb(out,game,cid,filename,icon,bytes);
        if (out && fclose(out)) ok=false;
    }
    if (ok && !cancelled() && installation_slot_free(game) && absent(dest) &&
        task_free(filename) && !cancelled() && !rename(stage,dest)) return 0;
    unlink(data); unlink(art); unlink(file); rmdir(stage);
    return 27;
}
