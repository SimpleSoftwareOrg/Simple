#include "apps/club/face/face_night.h"

#include "apps/club/face/face_hours.h"
#include "lib/fmt/eutime/eutime.h"

enum { OFFSET_S = 7200, HOUR_S = 3600, DAY_S = 86400, LAST_DAY = 84005 };

int32_t face_night_shown(int64_t now_utc) {
    int64_t latest_s = (int64_t)LAST_DAY * DAY_S;
    int64_t now_s = now_utc < 0 ? 0 : now_utc > latest_s ? latest_s : now_utc;
    int32_t day = eutime_local_day(now_s, OFFSET_S);
    int64_t changes_utc = eutime_local_to_utc(day, FACE_HOURS_TONIGHT_CHANGES * HOUR_S, OFFSET_S);
    if (now_s >= changes_utc || day == 0) {
        return day;
    }
    return day - 1;
}

int32_t face_night_last(int64_t now_utc) {
    int32_t shown = face_night_shown(now_utc);
    return shown > 0 ? shown - 1 : 0;
}
