#include "tools/lake/placereplay/placereplay_play.h"

#include "lib/base/core/parse.h"

enum { WITHOUT_DECISIONS = 6, WITH_DECISIONS = 7 };

static bool number_of(const char *text, uint32_t *number) {
    uint64_t parsed = 0;
    if (!core_parse_u64(core_str_from_cstr(text), &parsed) || parsed == 0 || parsed > PLACEREPLAY_MOST) return false;
    *number = parsed & UINT32_MAX;
    return true;
}

bool placereplay_request_of(int count, char *const *arguments, placereplay_request *request) {
    if (count != WITHOUT_DECISIONS && count != WITH_DECISIONS) return false;
    *request = (placereplay_request){.machines = arguments[1], .classes = arguments[2], .jobs = arguments[3]};
    if (!number_of(arguments[4], &request->copies) || !number_of(arguments[5], &request->seeds)) return false;
    if (count == WITHOUT_DECISIONS) return true;
    request->decisions = arguments[6];
    return request->copies == 1 && request->seeds == 1;
}
