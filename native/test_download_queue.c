#include "download_queue.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    unsigned q[4]={0}, n=0; int active=10;
    assert(queue_prioritize(q,&n,3,20) && n==1 && q[0]==20 && active==10);
    /* The caller waits for the worker; only then may B replace A. */
    assert(queue_commit_switch(q,&n,3,&active,20,true) && active==20 && n==1 && q[0]==10);
    assert(queue_prioritize(q,&n,3,10) && n==1);
    assert(queue_commit_switch(q,&n,3,&active,10,true) && active==10 && n==1 && q[0]==20);
    /* Retarget rapidly while stop is pending; both requests remain saved. */
    assert(queue_prioritize(q,&n,3,30) && queue_prioritize(q,&n,3,40));
    assert(n==3 && q[0]==40 && q[1]==30 && q[2]==20);
    assert(!queue_prioritize(q,&n,3,50) && n==3);
    assert(queue_prioritize(q,&n,3,20) && n==3 && q[0]==20);
    assert(queue_commit_switch(q,&n,3,&active,20,true) && active==20 && n==3 && q[2]==10);
    /* Completed previous transfer is not put back into paused list. */
    assert(queue_commit_switch(q,&n,3,&active,40,false) && active==40 && n==2);
    assert(queue_find(q,n,20)==-1);
    assert(!queue_commit_switch(q,&n,3,&active,99,true) && active==40);
    assert(queue_remove(q,&n,0)==30 && n==1 && q[0]==10);
    /* Restored list may contain one more item when no worker is active. */
    active=-1; n=4; q[0]=1;q[1]=2;q[2]=3;q[3]=4;
    assert(queue_commit_switch(q,&n,4,&active,4,false) && active==4 && n==3);
    puts("queue: switch A/B/A, retarget, capacity, completed, restore, remove OK");
}
