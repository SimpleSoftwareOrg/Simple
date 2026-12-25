#include "apps/club/face/face_night.h"

#include "apps/club/face/face_hours.h"
#include "lib/fmt/eutime/eutime.h"

enum { OFFSET_S = 7200, HOUR_S = 3600, DAY_S = 86400, LAST_DAY = 84005 };

int32_t face_night_shown(int64_t now_utc) {
    int64_t latest_s = (int64_t)LAST_DAY * DAY_S;
    int64_t now_s = now_utc < 0 ? 0 : now_utc > latest_s ? latest_s : now_utc;
    int64_t back_s = (int64_t)FACE_HOURS_TONIGHT_CHANGES * HOUR_S;
    int64_t shifted_s = now_s + eutime_offset_s(now_s, OFFSET_S) - back_s;
    int64_t day = shifted_s / DAY_S;
    if (day < 0 || day > LAST_DAY) {
        return 0;
    }
    return (int32_t)day;
}

int32_t face_night_last(int64_t now_utc) {
    int32_t shown = face_night_shown(now_utc);
    return shown > 0 ? shown - 1 : 0;
}
