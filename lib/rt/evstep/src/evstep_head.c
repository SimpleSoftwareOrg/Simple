#include "lib/rt/evstep/evstep.h"

ev_head evstep_head_of(const rawfile_record *record) {
    ev_head head = record->head;
    head.reserved = 0;
    if (record->type == RAWFILE_RECEIVED && head.kind != EV_KIND_STEP_REFUSED) head.cause = record->origin.seq;
    return head;
}
