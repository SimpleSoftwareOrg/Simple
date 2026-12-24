#include "systems/posting/editorial/busy_words/busy_words.h"

#include "lib/base/core/str.h"

static const char BUSY_HEX[] = "0123456789abcdef";

static void busy_put(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void busy_put_count(core_buf_t *out, uint32_t count, const char *what) {
    if (count == 0u) return;
    busy_put(out, " ");
    core_buf_put_u64(out, count);
    busy_put(out, what);
}

static void busy_put_id(core_buf_t *out, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t index = 0u; index < EDITORIAL_ID_BYTES; index++) {
        core_buf_put_char(out, BUSY_HEX[post_id[index] >> 4]);
        core_buf_put_char(out, BUSY_HEX[post_id[index] & 15u]);
    }
}

bool busy_words_refuse(core_buf_t *out, const posting_content_busy *busy, const char *kept) {
    uint32_t planned = busy->scheduled + busy->under_way + busy->live;
    if (planned + busy->leaving == 0u) return false;
    busy_put(out, "Refused: nothing was changed. A channel keeps its ");
    busy_put(out, kept);
    busy_put(out, " while posts of it are under way.");
    busy_put_count(out, busy->scheduled, " waiting for their time.");
    busy_put_count(out, busy->under_way, " due, being sent, or with a lost answer.");
    busy_put_count(out, busy->live, " online before the event, or without an event.");
    busy_put_count(out, busy->leaving, " withdrawn, but not yet deleted there.");
    if (planned > 0u) busy_put(out, " Withdraw them, or wait until the events have begun.");
    if (busy->leaving > 0u) busy_put(out, " The deletion must be done first; alerts says if a person has to help.");
    busy_put(out, " The first one: call show with post_id=");
    busy_put_id(out, busy->first_post);
    busy_put(out, ".\n");
    return true;
}
