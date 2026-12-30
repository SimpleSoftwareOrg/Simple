#include <string.h>

#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

_Static_assert((int)WEEK_TEXT_EVENTS_MAX >= (int)DRAFTING_EVENTS_CAP, "a round-up has room for every event of the book");

static const char *const COMPOSE_WEEK_DAYS[WEEK_TEXT_DAYS] = {
    "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const COMPOSE_WEEK_MONTHS[12] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"};

static const char COMPOSE_WEEK_NEXT[] =
    "next: nothing is stored. Change the text as you like, then call compose with key, channel, lang, brand, "
    "start_utc and text\n";

static posting_zone_setting posting_compose_week_zone(const posting_compose_run *run) {
    posting_zone_setting zone = {0};
    if (run->content->has_zone != 0) {
        memcpy(&zone, &run->content->zone, sizeof zone);
        if (posting_zone_valid(&zone)) return zone;
    }
    if (run->rules->zone_set != 0) {
        zone = (posting_zone_setting){
            .std_offset_s = run->rules->zone.std_offset_s,
            .dst_offset_s = run->rules->zone.dst_offset_s,
            .dst_start_month = run->rules->zone.dst_start.month,
            .dst_start_hour_utc = run->rules->zone.dst_start.hour_utc,
            .dst_end_month = run->rules->zone.dst_end.month,
            .dst_end_hour_utc = run->rules->zone.dst_end.hour_utc};
        if (posting_zone_valid(&zone)) return zone;
    }
    return (posting_zone_setting){0};
}

static bool posting_compose_week_year_u16(int32_t year, uint16_t *out) {
    if (year < POSTING_ZONE_FIRST_YEAR || year > POSTING_ZONE_LAST_YEAR) return false;
    return posting_values_narrow_u16((size_t)year, out);
}

static posting_when_moment posting_compose_week_moment(int32_t local_day) {
    int32_t year = 0;
    uint16_t year_u16 = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(local_day, &year, &month, &day);
    (void)posting_compose_week_year_u16(year, &year_u16);
    return (posting_when_moment){.year = year_u16, .month = month, .day = day,
                                 .weekday = posting_zone_weekday(local_day), .is_local = 1u};
}

static post_local_date posting_compose_week_local_day(int32_t local_day) {
    int32_t year = 0;
    uint16_t year_u16 = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    posting_zone_civil_from_day(local_day, &year, &month, &day);
    (void)posting_compose_week_year_u16(year, &year_u16);
    return (post_local_date){.year = year_u16, .month = month, .day = day,
                             .weekday = posting_zone_weekday(local_day)};
}

static bool posting_compose_week_over(const post_local_date *today, int32_t today_day, int32_t last_day) {
    if (today_day > last_day + 1) return true;
    return today_day == last_day + 1 && today->hour >= WEEK_TEXT_NIGHT_END_HOUR;
}

static void posting_compose_week_refuse_over(const posting_compose_run *run, int32_t last_day) {
    posting_when_moment moment = posting_compose_week_moment(last_day);
    posting_view_buf buf = {.data = run->scratch->words, .cap = sizeof run->scratch->words};
    posting_compose_answer answer = {.audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_BAD_ARGS};
    posting_view_buf_cstr(&buf, "Refused: this week is already over; its last night was ");
    posting_when_put_day(&buf, &moment);
    posting_view_buf_cstr(&buf, ".\n");
    answer.words = (core_str_t){buf.data, buf.used};
    posting_compose_answer_call(run, &answer);
}

static bool posting_compose_week_day_valid(int32_t week_day) {
    return week_day >= 0 && week_day <= POSTING_ZONE_LAST_DAY - (WEEK_TEXT_DAYS - 1);
}

static bool posting_compose_week_refuse_msg(const posting_compose_run *run, uint8_t audit, const char *words) {
    posting_compose_refuse(run, audit, POSTING_REASON_BAD_ARGS, words);
    return false;
}

static bool posting_compose_week_check_today(const posting_compose_run *run, int32_t week_day,
                                             const post_local_date *today) {
    int32_t today_day = posting_zone_day_from_civil(today->year, today->month, today->day);
    int32_t last_day = week_day + (WEEK_TEXT_DAYS - 1);
    if (posting_compose_week_over(today, today_day, last_day)) {
        posting_compose_week_refuse_over(run, last_day);
        return false;
    }
    if (week_day > today_day && week_day - today_day > POSTING_COMPOSE_WEEK_AHEAD_MAX) {
        return posting_compose_week_refuse_msg(run, POSTING_AUDIT_REFUSED,
                                               "Refused: week begins more than 366 days ahead.\n");
    }
    return true;
}

static bool posting_compose_week_check_range(const posting_compose_run *run, const posting_compose_input *input,
                                             const posting_zone_setting *zone) {
    post_local_date today = {0};
    if (!posting_compose_week_day_valid(input->week_day)) {
        return posting_compose_week_refuse_msg(run, POSTING_AUDIT_INVALID,
                                               "Refused: week must be a real date written YYYY-MM-DD.\n");
    }
    if (!posting_zone_local_date(zone, run->now_utc, &today)) return true;
    return posting_compose_week_check_today(run, input->week_day, &today);
}

static bool posting_compose_week_has_title(const drafting_event *event) {
    return event->name_len > 0 && event->name_len <= CALENDAR_TEXT_MAX;
}

static bool posting_compose_week_is_of_brand(const drafting_event *event, uint8_t brand) {
    if (brand == 0u || event->core.brand == brand) return true;
    return ((event->core.extra_brands >> (brand - 1u)) & 1u) != 0u;
}

static const char *posting_compose_week_reason(const drafting_event *event, const posting_compose_input *input,
                                               int64_t now_utc) {
    if (event->core.status == DRAFTING_STATUS_CANCELLED) return "cancelled";
    if (event->core.status != DRAFTING_STATUS_PUBLISHED) return "not published";
    if (posting_phase_of(event->core.start_utc, event->core.end_utc, now_utc) == POSTING_PHASE_OVER) {
        return "already over";
    }
    if (!posting_compose_week_is_of_brand(event, input->brand)) return "another brand";
    if (!posting_compose_week_has_title(event)) return "it has no title";
    return NULL;
}

static core_str_t posting_compose_week_link(const posting_compose_run *run, const drafting_event *event,
                                            const posting_compose_input *input, uint32_t row_index) {
    posting_compose_week_room *room = &run->scratch->week;
    posting_route_subject subject = {.channel = input->channel, .brand = event->core.brand,
                                     .extra_brands = event->core.extra_brands, .kind = event->core.kind,
                                     .is_named = 1u, .lang = {input->lang[0], input->lang[1]}, .needs_route = 1u};
    const posting_route_ids *ids = posting_route_ids_for(&run->content->places, &subject);
    core_str_t base = posting_route_id_of(ids, EDITORIAL_ROUTE_ID_OTHER);
    core_str_t slug = event->slug_len > 0 && event->slug_len <= CALENDAR_TEXT_MAX
                          ? (core_str_t){event->slug, event->slug_len}
                          : (core_str_t){NULL, 0};
    posting_content_button button;
    if (!input->links) return (core_str_t){NULL, 0};
    posting_content_button_of(base, slug, &button);
    if (button.status != POSTING_CONTENT_BUTTON_ADDRESS || button.len == 0) return (core_str_t){NULL, 0};
    memcpy(room->links[row_index], button.address, button.len);
    room->has_any_link = 1u;
    return (core_str_t){room->links[row_index], button.len};
}

static void posting_compose_week_add_skip(const posting_compose_run *run, uint16_t slot,
                                          const post_local_date *start, const char *reason) {
    const drafting_event *event = &run->drafting->events[slot];
    posting_compose_week_room *room = &run->scratch->week;
    uint32_t count = room->skip_count;
    posting_compose_week_skip *skip;
    if (count >= DRAFTING_EVENTS_CAP) return;
    skip = &room->skips[count];
    skip->start = *start;
    skip->sort_utc = event->core.start_utc;
    skip->reason = reason;
    skip->slot = slot;
    skip->has_title = posting_compose_week_has_title(event) ? 1u : 0u;
    room->skip_count = count + 1u;
}

static void posting_compose_week_keep_cancelled(const posting_compose_run *run, const drafting_event *event,
                                                const posting_compose_input *input, const post_local_date *start) {
    posting_compose_week_room *room = &run->scratch->week;
    week_text_event *item;
    if (event->core.status != DRAFTING_STATUS_CANCELLED) return;
    if (!posting_compose_week_is_of_brand(event, input->brand)) return;
    if (room->event_count >= WEEK_TEXT_EVENTS_MAX) return;
    item = &room->events[room->event_count];
    memcpy(item->event_id, event->event_id, EDITORIAL_ID_BYTES);
    item->start = *start;
    item->is_cancelled = 1u;
    room->event_count += 1u;
}

static void posting_compose_week_keep_event(const posting_compose_run *run, const drafting_event *event,
                                            const posting_compose_input *input, const post_local_date *start) {
    posting_compose_week_room *room = &run->scratch->week;
    week_text_event *item;
    if (room->event_count >= WEEK_TEXT_EVENTS_MAX) return;
    item = &room->events[room->event_count];
    memcpy(item->event_id, event->event_id, EDITORIAL_ID_BYTES);
    item->title = (core_str_t){event->name, event->name_len};
    item->start = *start;
    item->link = posting_compose_week_link(run, event, input, room->event_count);
    room->event_count += 1u;
}

static bool posting_compose_week_in_week(const post_local_date *start, int32_t week_day) {
    int32_t cal_day = posting_zone_day_from_civil(start->year, start->month, start->day);
    int32_t night_day = start->hour < WEEK_TEXT_NIGHT_END_HOUR ? cal_day - 1 : cal_day;
    return night_day >= week_day && night_day < week_day + WEEK_TEXT_DAYS;
}

static __attribute__((noinline)) void posting_compose_week_take_row(const posting_compose_run *run,
                                                                    uint16_t slot,
                                                                    const posting_compose_input *input,
                                                                    const posting_zone_setting *zone) {
    const drafting_event *event = &run->drafting->events[slot];
    post_local_date start = {0};
    const char *reason;
    if (event->used == 0 || event->has_core == 0) return;
    if (!posting_zone_local_date(zone, event->core.start_utc, &start)) return;
    if (!posting_compose_week_in_week(&start, input->week_day)) return;
    reason = posting_compose_week_reason(event, input, run->now_utc);
    if (reason == NULL) {
        posting_compose_week_keep_event(run, event, input, &start);
        return;
    }
    posting_compose_week_add_skip(run, slot, &start, reason);
    posting_compose_week_keep_cancelled(run, event, input, &start);
}

static bool posting_compose_week_skip_before(const posting_compose_week_skip *left,
                                             const posting_compose_week_skip *right) {
    if (left->sort_utc != right->sort_utc) return left->sort_utc < right->sort_utc;
    return left->slot < right->slot;
}

static void posting_compose_week_sort_skips(posting_compose_week_room *room) {
    for (uint32_t index = 1u; index < room->skip_count; index++) {
        posting_compose_week_skip held = room->skips[index];
        uint32_t place = index;
        while (place > 0u && posting_compose_week_skip_before(&held, &room->skips[place - 1u])) {
            room->skips[place] = room->skips[place - 1u];
            place -= 1u;
        }
        room->skips[place] = held;
    }
}

static __attribute__((noinline)) void posting_compose_week_collect(const posting_compose_run *run,
                                                                   const posting_compose_input *input,
                                                                   const posting_zone_setting *zone) {
    memset(&run->scratch->week, 0, sizeof run->scratch->week);
    for (uint16_t slot = 0u; slot < DRAFTING_EVENTS_CAP; slot++) {
        posting_compose_week_take_row(run, slot, input, zone);
    }
    posting_compose_week_sort_skips(&run->scratch->week);
}

static uint8_t posting_compose_week_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    if (lang[0] == 'e' && lang[1] == 'n') return POST_LANG_EN;
    if (lang[0] == 'b' && lang[1] == 'g') return POST_LANG_BG;
    return 0u;
}

static const char *posting_compose_week_form_words(const week_text_out *built, const posting_compose_input *input,
                                                   bool has_any_link) {
    if (built->form == WEEK_TEXT_FORM_FULL) return "full";
    if (built->form == WEEK_TEXT_FORM_NO_LINKS) return "without links, the text would be too long with them";
    if (built->form == WEEK_TEXT_FORM_SHORT) {
        return input->links && has_any_link ? "short days, without links" : "short days";
    }
    return "none";
}

static void posting_compose_week_put_when(posting_view_buf *buf, const post_local_date *start) {
    if (start->weekday < WEEK_TEXT_DAYS) posting_view_buf_cstr(buf, COMPOSE_WEEK_DAYS[start->weekday]);
    posting_view_buf_raw(buf, " ", 1u);
    posting_view_buf_u64(buf, start->day);
    posting_view_buf_raw(buf, " ", 1u);
    if (start->month >= 1u && start->month <= sizeof COMPOSE_WEEK_MONTHS / sizeof COMPOSE_WEEK_MONTHS[0]) {
        posting_view_buf_cstr(buf, COMPOSE_WEEK_MONTHS[start->month - 1u]);
    }
    posting_view_buf_clock(buf, start->hour, start->minute);
}

static void posting_compose_week_put_skip_line(posting_view_buf *buf, const posting_compose_run *run,
                                               const posting_compose_week_skip *skip) {
    const drafting_event *event = &run->drafting->events[skip->slot];
    posting_view_buf_cstr(buf, "not in the text: ");
    if (skip->has_title != 0) {
        posting_view_buf_plain(buf, event->name, event->name_len);
    } else {
        posting_view_buf_id(buf, "event ", event->event_id);
    }
    posting_view_buf_cstr(buf, ", ");
    posting_compose_week_put_when(buf, &skip->start);
    posting_view_buf_cstr(buf, " (");
    posting_view_buf_cstr(buf, skip->reason);
    posting_view_buf_cstr(buf, ")\n");
}

static void posting_compose_week_put_skips(posting_view_buf *buf, const posting_compose_run *run,
                                           const posting_compose_week_room *room) {
    uint32_t shown = room->skip_count < POSTING_COMPOSE_LISTED ? room->skip_count : POSTING_COMPOSE_LISTED;
    for (uint32_t index = 0u; index < shown; index++) {
        posting_compose_week_put_skip_line(buf, run, &room->skips[index]);
    }
    if (room->skip_count <= POSTING_COMPOSE_LISTED) return;
    posting_view_buf_cstr(buf, "and ");
    posting_view_buf_u64(buf, room->skip_count - POSTING_COMPOSE_LISTED);
    posting_view_buf_cstr(buf, " more\n");
}

static void posting_compose_week_put_fit(posting_view_buf *buf, const posting_compose_input *input,
                                         const week_text_out *built, bool has_any_link) {
    posting_view_buf_cstr(buf, "length: ");
    posting_view_buf_u64(buf, built->units);
    if (built->limit > 0u) {
        posting_view_buf_cstr(buf, " of ");
        posting_view_buf_u64(buf, built->limit);
    }
    posting_view_buf_cstr(buf, "\nform: ");
    posting_view_buf_cstr(buf, posting_compose_week_form_words(built, input, has_any_link));
    posting_view_buf_raw(buf, "\n", 1u);
}

static void posting_compose_week_put_head(posting_view_buf *buf, const posting_compose_input *input,
                                          const week_text_out *built, bool has_any_link) {
    posting_when_moment first = posting_compose_week_moment(input->week_day);
    posting_when_moment last = posting_compose_week_moment(input->week_day + WEEK_TEXT_DAYS - 1);
    posting_view_buf_cstr(buf, "week: ");
    posting_when_put_day(buf, &first);
    posting_view_buf_cstr(buf, " to ");
    posting_when_put_day(buf, &last);
    posting_view_buf_cstr(buf, "\nchannel: ");
    posting_view_buf_u64(buf, input->channel);
    posting_view_buf_cstr(buf, " lang=");
    posting_view_buf_raw(buf, input->lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_cstr(buf, "\nevents: ");
    posting_view_buf_u64(buf, built->event_count);
    posting_view_buf_raw(buf, "\n", 1u);
    if (built->outcome == WEEK_TEXT_OK) posting_compose_week_put_fit(buf, input, built, has_any_link);
}

static void posting_compose_week_put_incomplete(posting_view_buf *buf, const drafting_state *drafting) {
    uint32_t unapplied = drafting_unapplied_count(drafting);
    if (unapplied == 0u) return;
    posting_view_buf_cstr(buf, "note: the list may not be complete (");
    posting_view_buf_u64(buf, unapplied);
    posting_view_buf_cstr(buf, unapplied == 1u ? " calendar record could not be kept)\n"
                                               : " calendar records could not be kept)\n");
}

static void posting_compose_week_put_rules(posting_view_buf *buf, const posting_compose_run *run,
                                           const posting_compose_input *input, core_str_t proposed) {
    rules_text_answer *checked = &run->scratch->text_answer;
    rules_post_text_req req = {.bytes = (const uint8_t *)proposed.ptr, .length = proposed.len,
                               .channel = input->channel};
    posting_view_buf rule_buf = {.data = run->scratch->words, .cap = sizeof run->scratch->words};
    rules_check_post_text(run->rules, &req, checked);
    if (checked->allowed == 1u) return;
    posting_compose_put_rule_refusal(&rule_buf, proposed, checked);
    posting_view_buf_raw(buf, rule_buf.data, rule_buf.used);
    posting_view_buf_cstr(buf, "\ncompose will refuse this text until it is changed\n");
}

static void posting_compose_week_put_body(posting_view_buf *buf, const posting_compose_run *run,
                                          const posting_compose_input *input, posting_compose_answer *answer) {
    const week_text_out *built = &run->scratch->week.out;
    if (built->outcome == WEEK_TEXT_OK) {
        core_str_t proposed = {.ptr = built->text, .len = built->used};
        posting_compose_week_put_rules(buf, run, input, proposed);
        posting_view_buf_cstr(buf, COMPOSE_WEEK_NEXT);
        posting_view_buf_cstr(buf, "text:\n");
        answer->week_text = proposed;
        return;
    }
    week_text_say_refusal(buf, built);
    posting_view_buf_raw(buf, "\n", 1u);
    answer->audit_outcome = POSTING_AUDIT_REFUSED;
    answer->reason = built->outcome == WEEK_TEXT_TOO_LONG ? POSTING_REASON_TOO_LONG : POSTING_REASON_BAD_ARGS;
}

static __attribute__((noinline)) void posting_compose_week_reply(const posting_compose_run *run,
                                                                 const posting_compose_input *input,
                                                                 const week_text_out *built) {
    posting_compose_week_room *room = &run->scratch->week;
    posting_view_buf buf = {.data = room->head, .cap = sizeof room->head};
    posting_compose_answer answer = {.audit_outcome = POSTING_AUDIT_ALLOWED, .reason = POSTING_REASON_OK};
    posting_compose_week_put_head(&buf, input, built, room->has_any_link != 0u);
    posting_compose_week_put_incomplete(&buf, run->drafting);
    posting_compose_week_put_skips(&buf, run, room);
    posting_compose_week_put_body(&buf, run, input, &answer);
    answer.words = (core_str_t){.ptr = buf.data, .len = buf.used};
    posting_compose_answer_call(run, &answer);
}

void posting_compose_week_propose(const posting_compose_run *run, const posting_compose_input *input) {
    posting_zone_setting zone = posting_compose_week_zone(run);
    posting_compose_week_room *room = &run->scratch->week;
    const editorial_channel_desc *desc = &run->scratch->channel.desc;
    if (!posting_compose_channel_takes_drafts(run, input->channel)) return;
    if (!posting_compose_week_check_range(run, input, &zone)) return;
    posting_compose_week_collect(run, input, &zone);
    room->out = (week_text_out){.text = run->scratch->text, .cap = sizeof run->scratch->text};
    room->ask = (week_text_ask){
        .first_day = posting_compose_week_local_day(input->week_day), .events = room->events,
        .event_count = room->event_count, .text_max_units = desc->text_max_chars,
        .caption_max_units = desc->caption_max_chars, .language = posting_compose_week_lang(input->lang),
        .service = desc->service, .with_picture = input->with_picture ? 1u : 0u,
        .with_links = input->links ? 1u : 0u};
    (void)week_text_build(&room->ask, &room->out);
    posting_compose_week_reply(run, input, &room->out);
}
