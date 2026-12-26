#include "apps/club/face/night_lead/src/night_lead_internal.h"

bool night_lead_call_with_second(night_lead_call_plan *plan, night_lead_bufs *bufs) {
    char second[LEAD_LINE_BYTES];
    bufs->second = second;
    return night_lead_call_invoke(plan, bufs);
}
