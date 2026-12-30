#include "lib/base/core/units.h"
#include "systems/posting/editorial/kept_words/kept_words.h"

#include <stdbool.h>
#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/text_time/text_time.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static bool start_moved(const kept_words_case *kept) {
    return kept->start_before != kept->start_after;
}

static bool local_move(const kept_words_case *kept, text_time_move *move) {
    posting_zone_setting zone;
    if (kept->content == NULL || kept->content->has_zone == 0) return false;
    memcpy(&zone, &kept->content->zone, sizeof zone);
    if (!posting_zone_valid(&zone) || !posting_zone_local_date(&zone, kept->start_before, &move->before)) return false;
    return posting_zone_local_date(&zone, kept->start_after, &move->after);
}

static core_str_t with_new_time(const kept_words_case *kept, const text_time_move *move, answer_words_choice *choice) {
    text_time_out out = {.text = kept->room, .cap = kept->room_cap};
    choice->is_new_day = text_time_new_day(move) ? 1u : 0u;
    if (!text_time_apply(kept->text, move, &out)) return (core_str_t){0};
    choice->places = out.clocks + out.dates;
    return (core_str_t){out.text, out.used};
}

static void put_clock(posting_view_buf *buf, const post_local_date *date) {
    if (date->hour < CORE_DECIMAL_BASE) posting_view_buf_raw(buf, "0", 1u);
    posting_view_buf_u64(buf, date->hour);
    posting_view_buf_cstr(buf, date->minute < CORE_DECIMAL_BASE ? ":0" : ":");
    posting_view_buf_u64(buf, date->minute);
}

static void put_start(posting_view_buf *buf, const kept_words_case *kept, const text_time_move *move) {
    posting_view_buf_cstr(buf, "the start, from ");
    if (move != NULL && !text_time_new_day(move)) {
        put_clock(buf, &move->before);
        posting_view_buf_cstr(buf, " to ");
        put_clock(buf, &move->after);
        return;
    }
    approval_words_moment(buf, kept->content, kept->start_before);
    posting_view_buf_cstr(buf, " to ");
    approval_words_moment(buf, kept->content, kept->start_after);
}

static void put_changed_facts(posting_view_buf *buf, const kept_words_case *kept, const text_time_move *move) {
    bool moved = start_moved(kept);
    uint8_t changed = kept->changed;
    if (moved && (changed & DRAFT_EVENT_CHANGED_CORE) != 0) changed ^= DRAFT_EVENT_CHANGED_CORE;
    if (moved) put_start(buf, kept, move);
    answer_words_facts(buf, changed, !moved);
    if (!moved && changed == 0) answer_words_cause(buf, kept->stale_reason);
    posting_view_buf_cstr(buf, ".\n");
}

void kept_words_put(posting_view_buf *buf, const kept_words_case *kept) {
    answer_words_choice choice = {.is_moved = start_moved(kept) ? 1u : 0u};
    text_time_move move = {0};
    bool local = choice.is_moved != 0 && local_move(kept, &move);
    core_str_t retimed = {0};
    if (local) retimed = with_new_time(kept, &move, &choice);
    answer_words_kept(buf);
    put_changed_facts(buf, kept, local ? &move : NULL);
    answer_words_choose(buf, &choice);
    if (choice.places > 0) answer_words_new_time(buf, retimed, kept->keep_free);
}
