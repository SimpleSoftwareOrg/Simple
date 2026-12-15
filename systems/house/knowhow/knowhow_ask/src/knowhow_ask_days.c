#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { MICROS = 1000000, DAY_ROOM = 16 };

int32_t knowhow_ask_today(int64_t time_us) {
    return eutime_local_day(time_us / MICROS, KNOWHOW_ASK_UTC_OFFSET_S);
}

bool knowhow_ask_stale(const knowhow_keep_article *article, int32_t today) {
    int32_t since = article->marks.checked_day;
    if (since == 0) since = knowhow_ask_today(article->created_us);
    return (int64_t)today - since >= KNOWHOW_ASK_STALE_DAYS;
}

void knowhow_ask_put_day(rows *builder, int32_t day) {
    char text[DAY_ROOM] = {0};
    size_t bytes = eutime_day_to_text(day, text, sizeof text);
    rows_text(builder, KNOWHOW_ASK_KEY_TEXT, (core_str_t){text, bytes});
}
