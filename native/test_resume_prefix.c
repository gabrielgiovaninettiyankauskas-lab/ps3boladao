#include "resume_prefix.h"
#include <assert.h>
int main(void)
{
    FILE *f = tmpfile();
    assert(f);
    assert(fwrite("abcdef",1,6,f)==6);
    rewind(f);
    uint64_t remaining=6;
    char first[]="abc", second[]="defGHI", bad[]="abX";
    uint32_t n=3;
    assert(prefix_consume(f,&remaining,first,&n) && n==0 && remaining==3);
    n=6;
    assert(prefix_consume(f,&remaining,second,&n) && remaining==0 && n==3 && !memcmp(second,"GHI",3));
    rewind(f); remaining=6; n=3;
    assert(!prefix_consume(f,&remaining,bad,&n));
    rewind(f); remaining=10; n=6;
    char all[]="abcdef";
    assert(prefix_consume(f,&remaining,all,&n) && remaining==4 && !n);
    n=1; assert(!prefix_consume(f,&remaining,all,&n));
    fclose(f);
    puts("resume prefix: split chunks, trailing bytes, mismatch, unexpected EOF OK");
}
