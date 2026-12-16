#include "systems/venue/staff/worktime/tests/worktime_kit.h"

#include "lib/fmt/eutime/eutime.h"

enum { KIT_MINUTE_S = 60 };

int32_t worktime_kit_day(const char *text) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(text), &day) ? day : 0;
}

int64_t worktime_kit_at(const char *day, int32_t minute) {
    return eutime_local_to_utc(worktime_kit_day(day), minute * KIT_MINUTE_S, WORKTIME_UTC_OFFSET_S);
}

staff_contract worktime_kit_contract(const char *start_day) {
    return (staff_contract){.kind = STAFF_KIND_PART_TIME, .person = 1, .start_day = worktime_kit_day(start_day),
                            .daily_minutes = WORKTIME_KIT_DAILY};
}

staff_contract worktime_kit_summarised(const char *start_day, const char *period_first) {
    staff_contract contract = worktime_kit_contract(start_day);
    contract.reference_months = 1;
    contract.period_start_day = worktime_kit_day(period_first);
    return contract;
}
