#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/system/tests/posting_walk_kit.h"

enum {
    MORE_TOOL_CHANNEL = EDITORIAL_SETUP_TOOL_FIRST + 1,
    MORE_TOOL_DESC = EDITORIAL_SETUP_TOOL_FIRST + 2,
    MORE_TOOL_BASE = EDITORIAL_SETUP_TOOL_FIRST + 5,
    MORE_TOOL_LIMITS = EDITORIAL_SETUP_TOOL_FIRST + 6,
    MORE_TOOL_EDITORS = EDITORIAL_SETUP_TOOL_FIRST + 7,
    MORE_TOOL_APPROVERS = EDITORIAL_SETUP_TOOL_FIRST + 8,
    MORE_DAY_S = 86400,
    MORE_LIMIT_S = 60,
    MORE_EDITOR = 2,
    MORE_ROOM = 320,
    MORE_ARGS = 480
};

static const char MORE_FORM[] = "jpeg/*.jpeg";
static const char MORE_PICTURE[] = "https://media.example.test/square.jpg";
static const char MORE_STAFF[] = "-1005550001112";

static const posting_content_state *more_content(void) {
    return posting_bench_content(approval_kit_bench());
}

static const posting_content_channel *more_channel(void) {
    return &more_content()->channels[walk_now()->channel - 1u];
}

static uint64_t more_mark(const char *module) {
    const posting_bench *bench = approval_kit_bench();
    uint64_t mark = 1469598103934665603u;
    for (size_t index = 0; index < sizeof bench->instances / sizeof bench->instances[0]; index++) {
        const evplan_instance *one = &bench->instances[index];
        const unsigned char *bytes = one->state;
        if (one->module == NULL || bytes == NULL || strcmp(one->module->name, module) != 0) continue;
        for (uint32_t place = 0; place < one->module->state_bytes; place++) mark = (mark ^ bytes[place]) * 1099511628211u;
    }
    return mark;
}

static bool more_step(ctest_t *test, uint16_t kind, const void *fact, uint32_t size) {
    const evstep_rc outcome = posting_bench_step(approval_kit_bench(), kind, fact, size);
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool more_is_there(bool is_on) {
    (void)is_on;
    return true;
}

static bool more_same_zone(ctest_t *test, bool is_on) {
    (void)is_on;
    return walk_setting_rule(test, "zone", "\"std_offset_s\":7200,\"dst_offset_s\":7200,\"dst_start_month\":0,\"dst_start_hour_utc\":0,"
                                           "\"dst_end_month\":0,\"dst_end_hour_utc\":0");
}

static bool more_zone_is_the_same(bool is_on) {
    (void)is_on;
    return more_content()->has_zone != 0 && more_content()->zone.std_offset_s == 7200;
}

static bool more_same_folder(ctest_t *test, bool is_on) {
    (void)is_on;
    return walk_setting_tool(test, MORE_TOOL_BASE, "{\"base_url\":\"https://media.example.test/\"}");
}

static bool more_folder_is_the_same(bool is_on) {
    (void)is_on;
    return core_str_eq(posting_content_image_base(more_content()), core_str_from_cstr("https://media.example.test/"));
}

static void more_channel_args(char *args, size_t room, char side, unsigned mode) {
    const unsigned channel = walk_now()->channel;
    if (side == 'H') {
        (void)snprintf(args, room, "{\"channel\":%u,\"mode\":%u,\"enabled\":true,\"lang_count\":1,\"name\":\"chan\"}", channel, mode);
        return;
    }
    (void)snprintf(args, room, "{\"channel\":%u,\"mode\":%u,\"outcome_class\":2,\"service\":%u,\"enabled\":true,\"image_rule\":3,\"image_max\":4,"
                               "\"flags\":%u,\"media_formats\":1,\"text_max_chars\":2200,\"caption_max_chars\":1024,\"image_max_bytes\":5242880,"
                               "\"sched_max_s\":86400,\"langs\":[\"en\"],\"name\":\"chan\"}", channel, mode,
                   mode == EDITORIAL_MODE_API ? channel : 0u, (unsigned)walk_now()->flags);
}

static bool more_channel_is(ctest_t *test, unsigned mode) {
    char args[MORE_ARGS];
    more_channel_args(args, sizeof args, 'H', mode);
    return walk_setting_tool(test, MORE_TOOL_CHANNEL, args);
}

static bool more_same_channel(ctest_t *test, bool is_on) {
    (void)is_on;
    return more_channel_is(test, walk_now()->is_by_hand != 0 ? (unsigned)EDITORIAL_MODE_MANUAL : (unsigned)EDITORIAL_MODE_API);
}

static bool more_channel_is_the_same(bool is_on) {
    (void)is_on;
    return more_channel()->enabled != 0;
}

static bool more_gives_it_to_the_desk(ctest_t *test, bool is_on) {
    return walk_now()->is_by_hand == 0 && more_channel_is(test, is_on ? (unsigned)EDITORIAL_MODE_DESK : (unsigned)EDITORIAL_MODE_API);
}

static bool more_desk_has_it(bool is_on) {
    return (more_channel()->mode == EDITORIAL_MODE_DESK) == is_on;
}

static void more_begins_by_hand(void) {
    walk_world *world = walk_now();
    world->is_left_alone = 1;
    world->has_pack = 0;
    world->is_named = 0;
}

static bool more_catches_up(char side) {
    walk_world *world = walk_now();
    const bool is_behind = world->behind == side;
    if (!is_behind) world->is_by_hand = world->is_by_hand == 0;
    if (!is_behind && world->is_by_hand != 0) more_begins_by_hand();
    if (world->behind != 0) world->behind = 0;
    else world->behind = side == 'H' ? 'X' : 'H';
    return is_behind;
}

static bool more_side_changes(ctest_t *test, char side) {
    walk_world *world = walk_now();
    const uint16_t tool = side == 'H' ? MORE_TOOL_CHANNEL : MORE_TOOL_DESC;
    const uint8_t was_named = world->is_named;
    const bool is_catching_up = more_catches_up(side);
    char args[MORE_ARGS];
    more_channel_args(args, sizeof args, side, world->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API);
    if (world->is_by_hand != 0) return walk_setting_tool(test, tool, args);
    if (!walk_switch_back(test, tool, args)) return false;
    if (is_catching_up && was_named != 0) world->is_named = 1;
    return true;
}

static bool more_the_channel_tool(ctest_t *test, bool is_on) {
    (void)is_on;
    return more_side_changes(test, 'H');
}

static bool more_the_descriptor_tool(ctest_t *test, bool is_on) {
    (void)is_on;
    return more_side_changes(test, 'X');
}

static uint8_t more_mode(void) {
    return walk_now()->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API;
}

static bool more_the_channel_knows(bool is_on) {
    (void)is_on;
    return walk_now()->behind == 'H' || more_channel()->mode == more_mode();
}

static bool more_the_descriptor_knows(bool is_on) {
    (void)is_on;
    return walk_now()->behind == 'X' || more_channel()->desc.mode == more_mode();
}

static bool more_disables(ctest_t *test, bool is_on) {
    return walk_setting_descriptor(test, !is_on, false);
}

static bool more_is_disabled(bool is_on) {
    return (more_channel()->desc.enabled == 0) == is_on;
}

static bool more_square_only(ctest_t *test, bool is_on) {
    const evstep_rc outcome = e2e_seed_event_image(approval_kit_bench(), APPROVAL_KIT_EVENT, is_on ? "square" : "poster", MORE_PICTURE);
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool more_poster_is_gone(bool is_on) {
    const posting_content_event *event = walk_setting_event();
    return event != NULL && event->images_count == 1 && event->images[0].url_len == sizeof MORE_PICTURE - 1u &&
           (event->images[0].var_len == 6 && memcmp(event->images[0].variant, "square", 6) == 0) == is_on;
}

static const posting_route_row *more_route(bool is_general) {
    const posting_route_table *table = &more_content()->places;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_row *row = &table->routes[index];
        if (row->used != 0 && row->channel == walk_now()->channel && (row->route_id > E2E_PLAIN_RULES) == is_general) return row;
    }
    return NULL;
}

static bool more_sets_a_route(ctest_t *test, bool is_general, uint32_t lead_s, uint8_t enabled) {
    const posting_route_row *row = more_route(is_general);
    editorial_route_set route = {.lead_s = lead_s, .channel = walk_now()->channel, .enabled = enabled};
    if (row == NULL) return false;
    route.route_id = row->route_id;
    route.brand = row->brand;
    route.kind_mask = row->kind_mask;
    route.flags = row->flags;
    memcpy(route.lang, row->lang, sizeof route.lang);
    return more_step(test, EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static bool more_one_route_is(bool is_general, bool is_closed) {
    const posting_route_row *row = more_route(is_general);
    const posting_route_row *other = more_route(!is_general);
    return row != NULL && other != NULL && other->enabled != 0 && (row->enabled == 0) == is_closed;
}

static bool more_closes_its_route(ctest_t *test, bool is_on) {
    return more_sets_a_route(test, false, 0, is_on ? 0 : 1);
}

static bool more_its_route_is_closed(bool is_on) {
    return more_one_route_is(false, is_on);
}

static bool more_closes_the_general_route(ctest_t *test, bool is_on) {
    return more_sets_a_route(test, true, 0, is_on ? 0 : 1);
}

static bool more_the_general_route_is_closed(bool is_on) {
    return more_one_route_is(true, is_on);
}

static bool more_wants_a_day_before(ctest_t *test, bool is_on) {
    return more_sets_a_route(test, false, is_on ? MORE_DAY_S : 0, 1);
}

static bool more_a_day_before_is_wanted(bool is_on) {
    const posting_route_row *row = more_route(false);
    return row != NULL && (row->lead_s == MORE_DAY_S) == is_on;
}

static bool more_one_a_day(ctest_t *test, bool is_on) {
    char more[MORE_ROOM];
    (void)snprintf(more, sizeof more, "\"channel\":%u,\"lead_s\":0,\"min_gap_s\":%u,\"max_per_day\":%u,\"pref_hour\":12,\"pref_minute\":0,"
                   "\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":1",
                   (unsigned)walk_now()->channel, is_on ? (unsigned)MORE_DAY_S : 0u, is_on ? 1u : 9u);
    return walk_setting_rule(test, "cadence", more);
}

static bool more_is_one_a_day(bool is_on) {
    const rules_cadence_set *cadence = rules_channel_of(posting_bench_rules(approval_kit_bench()), walk_now()->channel);
    return cadence != NULL && cadence->max_per_day == (is_on ? 1 : 9);
}

static bool more_shortens_the_wait(ctest_t *test, bool is_on) {
    char args[MORE_ROOM];
    (void)snprintf(args, sizeof args, "{\"missed_limit_s\":%u}", is_on ? (unsigned)MORE_LIMIT_S : (unsigned)POSTING_MISSED_DEFAULT_S);
    return walk_setting_tool(test, MORE_TOOL_LIMITS, args);
}

static bool more_the_wait_is_short(bool is_on) {
    return (posting_bench_sync(approval_kit_bench())->missed_limit_s == MORE_LIMIT_S) == is_on;
}

static bool more_other_brand(ctest_t *test, bool is_on) {
    calendar_event_set event = {.start_utc = walk_now()->start_utc, .end_utc = walk_now()->start_utc + WALK_LENGTH_S, .brand = is_on ? 2 : 1,
                                .status = walk_now()->status};
    evstep_rc outcome = EVSTEP_ARG;
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    outcome = posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool more_is_of_the_other_brand(bool is_on) {
    const posting_content_event *event = walk_setting_event();
    return event != NULL && event->brand == (is_on ? 2 : 1);
}

static bool more_new_key(ctest_t *test, bool is_on) {
    const uint64_t before = more_mark("channels.chan_keys");
    const channels_key_changed key = {.at_utc = walk_clock(), .change = 1, .person = 9, .key = is_on ? 1 : 2, .action = 1, .is_set = 1};
    return more_step(test, CHANNELS_KEY_CHANGED, &key, sizeof key) && more_mark("channels.chan_keys") != before;
}

static bool more_looks_less_often(ctest_t *test, bool is_on) {
    const uint64_t before = more_mark("channels.watch");
    const channels_watch_config watch = {.person = 9, .first_delay_s = is_on ? 60 : 120, .repeat_s = 300, .watch_days = 1};
    return more_step(test, CHANNELS_WATCH_CONFIG, &watch, sizeof watch) && more_mark("channels.watch") != before;
}

static bool more_fixed_time(ctest_t *test, bool is_on) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char event_hex[WALK_HEX];
    char more[MORE_ROOM];
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    walk_hex(event_id, event_hex);
    (void)snprintf(more, sizeof more, "\"channel\":%u,\"event_id\":\"%s\"", (unsigned)walk_now()->channel, event_hex);
    if (!is_on) return walk_setting_rule(test, "slot_remove", more);
    (void)snprintf(more, sizeof more, "\"channel\":%u,\"event_id\":\"%s\",\"due_utc\":%lld", (unsigned)walk_now()->channel, event_hex,
                   (long long)POSTING_BENCH_START_UTC + 5000);
    return walk_setting_rule(test, "slot_set", more);
}

static bool more_time_is_fixed(bool is_on) {
    const rules_state *rules = posting_bench_rules(approval_kit_bench());
    uint8_t event_id[EDITORIAL_ID_BYTES];
    bool is_found = false;
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    for (size_t index = 0; index < RULES_SCHEDULED_MAX; index++) {
        const rules_slot_record *slot = &rules->scheduled[index];
        if (slot->used != 0 && slot->channel == walk_now()->channel && memcmp(slot->event_id, event_id, sizeof event_id) == 0) is_found = true;
    }
    return is_found == is_on;
}

static bool more_changes_the_week(ctest_t *test, bool is_on) {
    char more[MORE_ROOM];
    (void)snprintf(more, sizeof more, "\"channel\":%u", (unsigned)walk_now()->channel);
    return walk_setting_rule(test, is_on != walk_is_in_a_week() ? "week_batch_add" : "week_batch_remove", more);
}

static bool more_week_is_changed(bool is_on) {
    return rules_week_batch_enabled(posting_bench_rules(approval_kit_bench()), walk_now()->channel) == (is_on != walk_is_in_a_week());
}

static bool more_draft_form(ctest_t *test, bool is_on) {
    const posting_route_row *row = more_route(false);
    char more[MORE_ROOM];
    if (row == NULL) return false;
    (void)snprintf(more, sizeof more, "\"route_id\":%u,\"channel\":%u,\"enabled\":%s", (unsigned)row->route_id, (unsigned)walk_now()->channel,
                   is_on ? "true,\"parts\":[\"title\",\"date\"],\"date_style\":\"short\",\"image_max\":1" : "false");
    return walk_setting_rule(test, "route_form", more);
}

static bool more_form_is_drafted(bool is_on) {
    const posting_route_row *row = more_route(false);
    return row != NULL && (more_content()->places.forms[row->route_id - 1u].enabled != 0) == is_on;
}

static bool more_picture_form(ctest_t *test, bool is_on) {
    const evstep_rc outcome = e2e_set_image_prefix(approval_kit_bench(), walk_now()->channel, is_on ? MORE_FORM : "");
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool more_picture_has_its_form(bool is_on) {
    return more_content()->places.prefixes[walk_now()->channel - 1u].len == (is_on ? sizeof MORE_FORM - 1u : 0u);
}

static bool more_story(ctest_t *test, bool is_on) {
    const evstep_rc outcome = e2e_set_route_story(approval_kit_bench(), 0, walk_now()->channel, is_on ? 1 : 0);
    CHECK_EQ_I64(test, outcome, EVSTEP_DONE);
    return outcome == EVSTEP_DONE;
}

static bool more_story_is_on(bool is_on) {
    return (posting_route_story_of(&more_content()->places, 0, walk_now()->channel) != 0) == is_on;
}

static bool more_test_account(ctest_t *test, bool is_on) {
    const editorial_channel_account account = {.channel = walk_now()->channel, .account = is_on ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE};
    walk_now()->has_moved = 1;
    return more_step(test, EDITORIAL_CHANNEL_ACCOUNT, &account, sizeof account);
}

static bool more_account_is_the_test(bool is_on) {
    return (more_content()->places.channel_account[walk_now()->channel - 1u] == EDITORIAL_ACCOUNT_TEST) == is_on;
}

static bool more_own_picture(ctest_t *test, bool is_on) {
    static _Alignas(8) unsigned char room[sizeof(editorial_post_images_set) + sizeof(calendar_image_row)];
    const uint64_t before = more_mark("posting.content");
    editorial_post_images_set head = {.count = 1};
    calendar_image_row row = {.var_len = 6, .url_len = sizeof MORE_PICTURE - 1u};
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(row.variant, "poster", 6);
    memcpy(row.url, MORE_PICTURE, sizeof MORE_PICTURE - 1u);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, &row, sizeof row);
    return is_on && more_step(test, EDITORIAL_POST_IMAGES_SET, room, sizeof room) && more_mark("posting.content") != before;
}

static bool more_tells_the_staff(ctest_t *test, bool is_on) {
    const uint64_t before = more_mark("editorial.notices");
    char more[MORE_ROOM];
    (void)snprintf(more, sizeof more, "\"enabled\":%s,\"chat\":\"%s\",\"daily\":\"10:00\"", is_on ? "true" : "false", MORE_STAFF);
    return walk_setting_rule(test, "notices", more) && more_mark("editorial.notices") != before;
}

const walk_setting *walk_more_settings(size_t index) {
    static const walk_setting MORE[] = {
        {'Z', 0, 0, 0, more_same_zone, more_zone_is_the_same},
        {'B', 0, 0, 0, more_same_folder, more_folder_is_the_same},
        {'e', 0, 0, 0, more_same_channel, more_channel_is_the_same},
        {'D', WALK_HELD_ANYHOW, 0, 0, more_gives_it_to_the_desk, more_desk_has_it},
        {'H', 0, 0, 0, more_the_channel_tool, more_the_channel_knows},
        {'X', 0, 0, 0, more_the_descriptor_tool, more_the_descriptor_knows},
        {'g', WALK_HELD_ANYHOW, 0, 0, more_disables, more_is_disabled},
        {'I', 0, WALK_RENEWS_WHAT_WAITS, 0, more_square_only, more_poster_is_gone},
        {'1', 0, 0, 0, more_closes_its_route, more_its_route_is_closed},
        {'2', 0, 0, 0, more_closes_the_general_route, more_the_general_route_is_closed},
        {'L', 0, 0, 0, more_wants_a_day_before, more_a_day_before_is_wanted},
        {'m', 0, 0, 0, more_one_a_day, more_is_one_a_day},
        {'j', 0, 0, 0, more_shortens_the_wait, more_the_wait_is_short},
        {'E', 0, WALK_RENEWS_A_DRAFT, 0, more_other_brand, more_is_of_the_other_brand},
        {'K', 0, 0, 0, more_new_key, more_is_there},
        {'W', 0, 0, 0, more_looks_less_often, more_is_there},
        {'u', 0, 0, 0, more_fixed_time, more_time_is_fixed},
        {'v', 0, 0, 0, more_changes_the_week, more_week_is_changed},
        {'F', 0, WALK_RENEWS_A_WAITING_DRAFT, 0, more_draft_form, more_form_is_drafted},
        {'J', 0, WALK_RENEWS_WHAT_WAITS, 1, more_picture_form, more_picture_has_its_form},
        {'S', 0, WALK_RENEWS_EVERY_KIND, 1, more_story, more_story_is_on},
        {'A', 0, WALK_RENEWS_EVERY_KIND, 1, more_test_account, more_account_is_the_test},
        {'O', 0, 0, 0, more_own_picture, more_is_there},
        {'N', 0, 0, 0, more_tells_the_staff, more_is_there}};
    return index < sizeof MORE / sizeof MORE[0] ? &MORE[index] : NULL;
}

bool walk_is_a_notice(const char *bytes, size_t length) {
    const size_t size = sizeof MORE_STAFF - 1u;
    for (size_t start = 0; start + size <= length; start++) {
        if (memcmp(bytes + start, MORE_STAFF, size) == 0) return true;
    }
    return false;
}

void walk_answer_a_notice(void) {
    static const char body[] = "{\"ok\":true,\"result\":{\"message_id\":700,\"chat\":{\"id\":-1005550001112,\"type\":\"supergroup\"}}}";
    const e2e_answer_spec spec = {.status = 200, .exchanged = 1, .body = body};
    const uint64_t go_seq = walk_now()->notice_seq;
    if (go_seq == 0) return;
    walk_now()->notice_seq = 0;
    (void)walk_answer_to(go_seq, &spec);
    walk_read_log();
}

static bool more_names_the_post(void) {
    char own[WALK_HEX];
    walk_name_post(own);
    return approval_kit_says("Winter Show") || approval_kit_says("written by a person") || approval_kit_says(own);
}

static bool more_takes_the_right(ctest_t *test, char code) {
    const people_removed person = {.person = APPROVAL_KIT_PERSON};
    uint64_t before = 0;
    char args[MORE_ROOM];
    walk_make_an_owner(test);
    before = more_mark("assist.manual_ask");
    if (code == 'l') {
        return posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_REMOVED, &person, sizeof person) == EVSTEP_DONE;
    }
    (void)snprintf(args, sizeof args, "{\"person\":%u,%s}", (unsigned)APPROVAL_KIT_PERSON, code == 'k' ? "\"role\":0" : "\"enabled\":false");
    return walk_setting_tool(test, code == 'k' ? MORE_TOOL_EDITORS : MORE_TOOL_APPROVERS, args) && more_mark("assist.manual_ask") != before;
}

static bool more_gives_the_right_back(ctest_t *test) {
    const editorial_posting_editor_set editor = {.person = APPROVAL_KIT_PERSON, .role = MORE_EDITOR};
    const editorial_posting_approver_set approver = {.person = APPROVAL_KIT_PERSON, .enabled = 1};
    walk_make_an_owner(test);
    return more_step(test, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor) &&
           more_step(test, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver);
}

bool walk_the_approver_goes(ctest_t *test, char code) {
    const posts_entry *post = approval_kit_post();
    const bool is_theirs = post != NULL && post->approver == APPROVAL_KIT_PERSON;
    const bool is_planned = is_theirs && walk_is_wanted() && walk_online() == 0 && walk_now()->call.is_open == 0 && walk_open_loss(NULL) == NULL;
    if (!more_takes_the_right(test, code)) return false;
    if (is_planned && code != 'l' && !more_names_the_post()) {
        walk_note(WALK_RULE_APPROVER, "the approver is gone, and the answer names no planned post of theirs", "");
    }
    if (code == 'a' && walk_act(test, 'a')) return false;
    return more_gives_the_right_back(test);
}
