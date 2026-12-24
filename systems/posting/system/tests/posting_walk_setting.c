#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_walk_kit.h"

enum {
    SETTING_TOOL_CHANNEL = EDITORIAL_SETUP_TOOL_FIRST + 1,
    SETTING_TOOL_DESC = EDITORIAL_SETUP_TOOL_FIRST + 2,
    SETTING_TOOL_BASE = EDITORIAL_SETUP_TOOL_FIRST + 5,
    SETTING_TOOL_LIMITS = EDITORIAL_SETUP_TOOL_FIRST + 6,
    SETTING_TOOL_RULE = EDITORIAL_SETUP_TOOL_FIRST + 9,
    SETTING_DAY_S = 86400,
    SETTING_LIMIT_S = 3600,
    SETTING_ALL_DAYS = 127,
    SETTING_ROOM = 640,
    SETTING_ROW = 128
};

static const char SETTING_FOLDER[] = "https://pics.example.test/";

static const posting_content_state *setting_content(void) {
    return posting_bench_content(approval_kit_bench());
}

const posting_content_event *walk_setting_event(void) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    for (uint32_t index = 0; index < POSTING_CONTENT_EVENTS_CAP; index++) {
        const posting_content_event *event = &setting_content()->events[index];
        if (event->used != 0 && memcmp(event->event_id, event_id, sizeof event_id) == 0) return event;
    }
    return NULL;
}

static const posting_content_channel *setting_channel(void) {
    return &setting_content()->channels[walk_now()->channel - 1u];
}

bool walk_setting_tool(ctest_t *test, uint16_t tool, const char *args) {
    walk_make_an_owner(test);
    return approval_kit_tool(test, tool, args);
}

static bool setting_is_done(ctest_t *test, evstep_rc outcome) {
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool setting_pauses(ctest_t *test, bool is_on) {
    return setting_is_done(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, is_on ? 0 : 1));
}

static bool setting_is_paused(bool is_on) {
    return (posting_bench_sync(approval_kit_bench())->channels[walk_now()->channel - 1u].switch_on == 0) == is_on;
}

static bool setting_disables(ctest_t *test, bool is_on) {
    char args[SETTING_ROOM];
    (void)snprintf(args, sizeof args, "{\"channel\":%u,\"mode\":%u,\"enabled\":%s,\"lang_count\":1,\"name\":\"chan\"}", (unsigned)walk_now()->channel,
                   walk_now()->is_by_hand != 0 ? (unsigned)EDITORIAL_MODE_MANUAL : (unsigned)EDITORIAL_MODE_API, is_on ? "false" : "true");
    return walk_setting_tool(test, SETTING_TOOL_CHANNEL, args);
}

static bool setting_is_disabled(bool is_on) {
    return (setting_channel()->enabled == 0) == is_on;
}

bool walk_setting_rule(ctest_t *test, const char *kind, const char *more) {
    char args[SETTING_ROOM];
    (void)snprintf(args, sizeof args, "{\"kind\":\"%s\",%s}", kind, more);
    return walk_setting_tool(test, SETTING_TOOL_RULE, args);
}

static bool setting_forbids_words(ctest_t *test, bool is_on) {
    const char *kind = is_on ? "term_add" : "term_remove";
    return walk_setting_rule(test, kind, "\"term\":\"dance\"") && walk_setting_rule(test, kind, "\"term\":\"number\"");
}

static bool setting_words_are_forbidden(bool is_on) {
    static const char *const TEXTS[] = {"Come and dance", "Text number 2"};
    rules_text_answer answer;
    for (size_t index = 0; index < sizeof TEXTS / sizeof TEXTS[0]; index++) {
        rules_check_text(posting_bench_rules(approval_kit_bench()), (const uint8_t *)TEXTS[index], strlen(TEXTS[index]), &answer);
        if ((answer.allowed == 0) != is_on) return false;
    }
    return true;
}

static bool setting_has_cadence(ctest_t *test, unsigned quiet_days, bool forbids) {
    char more[SETTING_ROOM];
    (void)snprintf(more, sizeof more, "\"channel\":%u,\"lead_s\":0,\"min_gap_s\":0,\"max_per_day\":9,\"pref_hour\":12,\"pref_minute\":0,"
                   "\"quiet_weekdays\":%u,\"forbid_prices\":%s,\"order_rank\":1", (unsigned)walk_now()->channel, quiet_days, forbids ? "true" : "false");
    return walk_setting_rule(test, "cadence", more);
}

static bool setting_forbids_prices(ctest_t *test, bool is_on) {
    return walk_now()->price_from != 0 && setting_has_cadence(test, 0, is_on);
}

static bool setting_prices_are_forbidden(bool is_on) {
    const rules_cadence_set *cadence = rules_channel_of(posting_bench_rules(approval_kit_bench()), walk_now()->channel);
    return cadence != NULL && (cadence->forbid_prices != 0) == is_on;
}

static bool setting_quiets_all_days(ctest_t *test, bool is_on) {
    return setting_has_cadence(test, is_on ? SETTING_ALL_DAYS : 0u, false);
}

static bool setting_all_days_are_quiet(bool is_on) {
    const rules_cadence_set *cadence = rules_channel_of(posting_bench_rules(approval_kit_bench()), walk_now()->channel);
    return cadence != NULL && cadence->quiet_weekdays == (is_on ? SETTING_ALL_DAYS : 0);
}

static int32_t setting_day(void) {
    return (int32_t)(POSTING_BENCH_START_UTC / SETTING_DAY_S);
}

static bool setting_quiets_a_day(ctest_t *test, bool is_on) {
    char more[SETTING_ROW];
    (void)snprintf(more, sizeof more, "\"local_day\":%d", (int)setting_day());
    return walk_setting_rule(test, is_on ? "quiet_date_add" : "quiet_date_remove", more);
}

static bool setting_a_day_is_quiet(bool is_on) {
    return rules_quiet_date_has(posting_bench_rules(approval_kit_bench()), setting_day()) == is_on;
}

static bool setting_moves_the_zone(ctest_t *test, bool is_on) {
    char more[SETTING_ROOM];
    (void)snprintf(more, sizeof more, "\"std_offset_s\":%u,\"dst_offset_s\":%u,\"dst_start_month\":0,\"dst_start_hour_utc\":0,\"dst_end_month\":0,"
                   "\"dst_end_hour_utc\":0", is_on ? 3600u : 7200u, is_on ? 3600u : 7200u);
    walk_now()->zone_behind = is_on ? 60 : 0;
    return walk_setting_rule(test, "zone", more);
}

static bool setting_zone_is_moved(bool is_on) {
    return setting_content()->has_zone != 0 && setting_content()->zone.std_offset_s == (is_on ? 3600 : 7200);
}

static bool setting_folder_is(ctest_t *test, const char *folder) {
    char args[SETTING_ROOM];
    (void)snprintf(args, sizeof args, "{\"base_url\":\"%s\"}", folder);
    return walk_setting_tool(test, SETTING_TOOL_BASE, args);
}

static bool setting_folder_reads(const char *folder) {
    return core_str_eq(posting_content_image_base(setting_content()), core_str_from_cstr(folder));
}

static bool setting_moves_the_folder(ctest_t *test, bool is_on) {
    return setting_folder_is(test, is_on ? SETTING_FOLDER : "https://media.example.test/");
}

static bool setting_folder_is_moved(bool is_on) {
    return setting_folder_reads(is_on ? SETTING_FOLDER : "https://media.example.test/");
}

static bool setting_clears_the_folder(ctest_t *test, bool is_on) {
    return setting_folder_is(test, is_on ? "" : "https://media.example.test/");
}

static bool setting_folder_is_cleared(bool is_on) {
    return setting_folder_reads(is_on ? "" : "https://media.example.test/");
}

bool walk_setting_descriptor(ctest_t *test, bool is_enabled, bool is_short) {
    char args[SETTING_ROOM];
    (void)snprintf(args, sizeof args, "{\"channel\":%u,\"mode\":1,\"outcome_class\":2,\"service\":%u,\"enabled\":%s,\"image_rule\":3,\"image_max\":4,"
                   "\"flags\":%u,\"media_formats\":1,\"text_max_chars\":%u,\"caption_max_chars\":%u,\"image_max_bytes\":5242880,\"sched_max_s\":86400,"
                   "\"langs\":[\"en\"],\"name\":\"chan\"}", (unsigned)walk_now()->channel, (unsigned)walk_now()->channel, is_enabled ? "true" : "false",
                   (unsigned)walk_now()->flags, is_short ? 5u : 2200u, is_short ? 5u : 1024u);
    return walk_now()->is_by_hand == 0 && walk_setting_tool(test, SETTING_TOOL_DESC, args);
}

static bool setting_limits_the_text(ctest_t *test, bool is_on) {
    return walk_setting_descriptor(test, true, is_on);
}

static bool setting_text_is_limited(bool is_on) {
    return setting_channel()->desc.text_max_chars == (is_on ? 5u : 2200u) && setting_channel()->desc.flags == walk_now()->flags;
}

static bool setting_route_is(ctest_t *test, const editorial_route_set *route) {
    return setting_is_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_SET, route, sizeof *route));
}

static bool setting_closes_the_routes(ctest_t *test, bool is_on) {
    const posting_route_table *table = &setting_content()->places;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_row *row = &table->routes[index];
        const editorial_route_set route = {.lead_s = row->lead_s, .route_id = row->route_id, .channel = row->channel, .brand = row->brand,
                                           .kind_mask = row->kind_mask,
                                           .enabled = is_on ? 0 : 1, .lang = {row->lang[0], row->lang[1]}, .flags = row->flags};
        if (row->used != 0 && row->channel == walk_now()->channel && !setting_route_is(test, &route)) return false;
    }
    return true;
}

static bool setting_routes_are_closed(bool is_on) {
    const posting_route_table *table = &setting_content()->places;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_row *row = &table->routes[index];
        if (row->used == 0 || row->channel != walk_now()->channel) continue;
        if ((row->enabled == 0) != is_on) return false;
        seen += 1u;
    }
    return seen > 0;
}

static bool setting_sells_tickets(ctest_t *test, bool is_on) {
    static _Alignas(8) unsigned char room[sizeof(calendar_event_tickets_set) + sizeof(calendar_ticket_row)];
    calendar_event_tickets_set head = {.count = 1};
    calendar_ticket_row row = {.price = is_on ? 4000 : 4500, .en_len = 4, .bg_len = 4};
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(row.name_en, "Door", 4);
    memcpy(row.name_bg, "Door", 4);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, &row, sizeof row);
    return setting_is_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, room, sizeof room));
}

static bool setting_tickets_are_sold(bool is_on) {
    const posting_content_event *event = walk_setting_event();
    return event != NULL && event->tickets_count == 1 && event->tickets[0].price == (is_on ? 4000 : 4500);
}

static const char *setting_words(bool is_on) {
    return is_on ? "Come and dance all night" : "Come and dance till dawn";
}

static bool setting_writes_the_event(ctest_t *test, bool is_on) {
    static _Alignas(8) unsigned char room[sizeof(calendar_event_content_set) + 32];
    const size_t length = strlen(setting_words(is_on));
    calendar_event_content_set content = {.description_en_bytes = (uint16_t)length};
    posting_bench_id(content.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &content, sizeof content);
    memcpy(room + sizeof content, setting_words(is_on), length);
    return setting_is_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, room,
                                                   (uint32_t)(sizeof content + length)));
}

static bool setting_event_is_written(bool is_on) {
    const posting_content_event *event = walk_setting_event();
    const size_t length = strlen(setting_words(is_on));
    return event != NULL && event->description_en_bytes == length && memcmp(event->description_en, setting_words(is_on), length) == 0;
}

static const char *setting_picture(bool is_on) {
    return is_on ? "https://media.example.test/new-poster.jpg" : "https://media.example.test/old-poster.jpg";
}

static bool setting_changes_the_picture(ctest_t *test, bool is_on) {
    return setting_is_done(test, e2e_seed_event_image(approval_kit_bench(), APPROVAL_KIT_EVENT, "poster", setting_picture(is_on)));
}

static bool setting_picture_is_changed(bool is_on) {
    const posting_content_event *event = walk_setting_event();
    const size_t length = strlen(setting_picture(is_on));
    return event != NULL && event->images_count == 1 && event->images[0].url_len == length && memcmp(event->images[0].url, setting_picture(is_on), length) == 0;
}

static bool setting_moves_the_page(ctest_t *test, bool is_on) {
    approval_kit_slug(test, is_on ? "winter-gala-01-15" : "winter-show-01-15");
    return true;
}

static bool setting_page_is_moved(bool is_on) {
    const char *slug = is_on ? "winter-gala-01-15" : "winter-show-01-15";
    const posting_content_event *event = walk_setting_event();
    return event != NULL && event->slug_len == strlen(slug) && memcmp(event->slug, slug, strlen(slug)) == 0;
}

static const walk_setting WALK_SETTINGS[] = {
    {'o', WALK_HELD_ANYHOW, 0, 0, setting_pauses, setting_is_paused},
    {'f', WALK_HELD_ANYHOW, 0, 0, setting_disables, setting_is_disabled},
    {'r', WALK_HELD_FOR_ITS_EVENT, 0, 0, setting_closes_the_routes, setting_routes_are_closed},
    {'w', WALK_HELD_ANYHOW, 0, 0, setting_forbids_words, setting_words_are_forbidden},
    {'p', WALK_HELD_FOR_ITS_PRICE, 0, 0, setting_forbids_prices, setting_prices_are_forbidden},
    {'q', WALK_HELD_EVERY_DAY, 0, 0, setting_quiets_all_days, setting_all_days_are_quiet},
    {'d', WALK_HELD_TODAY, 0, 0, setting_quiets_a_day, setting_a_day_is_quiet},
    {'c', WALK_HELD_ANYHOW, 0, 0, setting_limits_the_text, setting_text_is_limited},
    {'z', 0, WALK_RENEWS_WHAT_WAITS, 1, setting_moves_the_zone, setting_zone_is_moved},
    {'t', 0, WALK_RENEWS_A_DRAFT, 0, setting_sells_tickets, setting_tickets_are_sold},
    {'x', 0, WALK_RENEWS_A_DRAFT, 0, setting_writes_the_event, setting_event_is_written},
    {'s', 0, WALK_RENEWS, 1, setting_moves_the_page, setting_page_is_moved},
    {'i', 0, WALK_RENEWS_WHAT_WAITS, 0, setting_changes_the_picture, setting_picture_is_changed},
    {'b', 0, WALK_RENEWS_WHAT_WAITS, 1, setting_moves_the_folder, setting_folder_is_moved},
    {'n', 0, WALK_RENEWS_WHAT_WAITS, 1, setting_clears_the_folder, setting_folder_is_cleared}};

static bool setting_holds(const walk_setting *setting) {
    const walk_world *world = walk_now();
    if (setting->held == WALK_HELD_FOR_ITS_EVENT) return !walk_has_no_event();
    if (setting->held == WALK_HELD_FOR_ITS_PRICE) return world->approved_text >= world->price_from;
    if (setting->held == WALK_HELD_TODAY) return (walk_clock() + 7200) / SETTING_DAY_S == setting_day();
    return setting->held != 0;
}

static const walk_setting *setting_at(size_t index) {
    const size_t count = sizeof WALK_SETTINGS / sizeof WALK_SETTINGS[0];
    return index < count ? &WALK_SETTINGS[index] : walk_more_settings(index - count);
}

static bool setting_is_on(size_t index) {
    return (walk_now()->settings >> index & 1u) != 0;
}

bool walk_setting_is_on(char code) {
    for (size_t index = 0; setting_at(index) != NULL; index++) {
        if (setting_at(index)->code == code) return setting_is_on(index);
    }
    return false;
}

static bool setting_day_was_chosen(size_t index) {
    const walk_world *world = walk_now();
    const uint8_t held = setting_at(index)->held;
    if (held != WALK_HELD_TODAY && held != WALK_HELD_EVERY_DAY) return false;
    return world->chosen_utc != 0 && world->chosen_utc == world->planned_utc && (world->chosen_settings >> index & 1u) != 0;
}

bool walk_is_held(void) {
    for (size_t index = 0; setting_at(index) != NULL; index++) {
        if (setting_is_on(index) && setting_holds(setting_at(index)) && !setting_day_was_chosen(index)) return true;
    }
    return false;
}

bool walk_settings_are_there(void) {
    const bool has_event = walk_now()->status != WALK_REMOVED;
    for (size_t index = 0; setting_at(index) != NULL; index++) {
        const walk_setting *setting = setting_at(index);
        if (setting_is_on(index) && (has_event || setting->renews == 0) && !setting->has_arrived(true)) return false;
    }
    return true;
}

static bool setting_renews(uint8_t renews) {
    if (renews == WALK_RENEWS_A_DRAFT) return walk_now()->kind != WALK_BY_HAND;
    if (renews == WALK_RENEWS_A_WAITING_DRAFT) return walk_now()->kind != WALK_BY_HAND && walk_online() == 0;
    if (renews == WALK_RENEWS_EVERY_KIND && walk_now()->call.is_open != 0) return false;
    return renews == WALK_RENEWS || (renews != 0 && walk_online() == 0);
}

static void setting_renews_the_post(const walk_setting *setting, uint64_t mark, bool is_on) {
    walk_world *world = walk_now();
    const bool is_undone = setting->goes_back != 0 && !is_on;
    if (!setting_renews(setting->renews) || (is_undone && (world->renewed & mark) == 0)) return;
    walk_event_changed();
    world->renewed ^= mark;
    if (is_undone) world->version -= 2u;
}

static bool setting_changes(ctest_t *test, size_t index) {
    const walk_setting *setting = setting_at(index);
    const bool is_on = !setting_is_on(index);
    if (setting->renews != 0 && setting->renews != WALK_RENEWS_EVERY_KIND && walk_has_no_event()) return false;
    if (!setting->change(test, is_on) || !setting->has_arrived(is_on)) return false;
    walk_now()->settings ^= (uint64_t)1 << index;
    walk_now()->chosen_settings &= walk_now()->settings;
    setting_renews_the_post(setting, (uint64_t)1 << index, is_on);
    walk_read_log();
    return true;
}

static bool setting_starts_to_name_prices(void) {
    if (walk_now()->price_from != 0) return false;
    walk_now()->price_from = walk_now()->texts + 1u;
    return true;
}

static bool setting_limits_the_wait(ctest_t *test) {
    char args[SETTING_ROW];
    (void)snprintf(args, sizeof args, "{\"missed_limit_s\":%u}", (unsigned)SETTING_LIMIT_S);
    return walk_setting_tool(test, SETTING_TOOL_LIMITS, args) && posting_bench_sync(approval_kit_bench())->missed_limit_s == SETTING_LIMIT_S;
}

static bool setting_waits_too_long(ctest_t *test) {
    if (walk_now()->call.is_open != 0 || !setting_limits_the_wait(test)) return false;
    walk_pass(1u);
    if (walk_is_held() && walk_online() == 0 && walk_clock() + WALK_TOO_LONG_S > walk_now()->planned_utc + SETTING_LIMIT_S) {
        walk_now()->missed_utc = walk_now()->planned_utc;
    }
    walk_pass(WALK_TOO_LONG_S);
    return true;
}

bool walk_changes_a_setting(ctest_t *test, char code) {
    if (code == 'a' || code == 'k' || code == 'l') return walk_the_approver_goes(test, code);
    if (code == 'P') return setting_starts_to_name_prices();
    if (code == 'y') return walk_posts_the_pack(test);
    if (code == 'T') return walk_twin_has_too_many_calls();
    if (code == 'h') return setting_waits_too_long(test);
    for (size_t index = 0; setting_at(index) != NULL; index++) {
        if (setting_at(index)->code == code) return setting_changes(test, index);
    }
    return false;
}
