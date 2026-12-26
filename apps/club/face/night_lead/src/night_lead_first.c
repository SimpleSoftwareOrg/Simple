#include "apps/club/face/night_lead/src/night_lead_internal.h"

bool night_lead_call_with_first(night_lead_call_plan *plan, night_lead_bufs *bufs) {
    char first[LEAD_LINE_BYTES];
    bufs->first = first;
    return night_lead_call_with_second(plan, bufs);
}
