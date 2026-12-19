#include "transfer_control.h"
#include "download_queue.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    unsigned q[5]={0}, n=0; int active=11;
    TransferState state=DOWNLOADING;
    assert(switch_action(active,22,state,false)==SWITCH_STOP);
    assert(queue_prioritize(q,&n,4,22));
    /* Viewing the old transfer must not remove the already scheduled switch. */
    assert(switch_action(active,11,state,false)==SWITCH_VIEW && n==1 && q[0]==22);
    assert(switch_action(active,22,VERIFYING,false)==SWITCH_STOP);
    assert(switch_action(active,22,EXPORTING,false)==SWITCH_STOP);
    assert(switch_action(active,22,PAUSED,false)==SWITCH_BEGIN);
    assert(queue_commit_switch(q,&n,4,&active,22,switch_keep_previous(active,PAUSED)));
    assert(active==22 && n==1 && q[0]==11);
    assert(switch_action(active,11,DOWNLOADING,false)==SWITCH_STOP);
    assert(queue_commit_switch(q,&n,4,&active,11,switch_keep_previous(active,PAUSED)));
    assert(active==11 && n==1 && q[0]==22);
    assert(!switch_keep_previous(11,COMPLETE) && !switch_keep_previous(11,EXPORTED));
    assert(switch_action(-1,33,COMPLETE,true)==SWITCH_STOP);
    assert(switch_action(-1,33,COMPLETE,false)==SWITCH_BEGIN);
    puts("transfer control: scheduled target survives view, pause/verify/export, A/B/A, cover and terminal states OK");
}
