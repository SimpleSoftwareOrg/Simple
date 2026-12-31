#include "lib/drv/rootload/src/rootload_internal.h"

static const char DAMAGED[] = "the file application in the data directory is damaged; it may name a place in the event file that has to be put back";
static const char UNREAD[] = "the file application in the data directory cannot be read";

const char *rootload_answer_load(rootload_next *next, const ports_kfs_t *data) {
    const rootplan_loaded loaded = rootplan_load(&next->plan, data);
    next->may_pass = loaded == ROOTPLAN_UNREAD;
    if (loaded == ROOTPLAN_UNREAD) return UNREAD;
    if (loaded == ROOTPLAN_DAMAGED) return DAMAGED;
    if (next->plan.used_up) rootload_refuse(next, next->plan.answer.sentence);
    return NULL;
}
