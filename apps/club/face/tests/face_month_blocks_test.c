#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/pages.h"
#include "apps/club/face/reach/face_viewer.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/screens/clubd_program.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/words/words.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum {
    MONTH_BLK_STEPS = 200,
    MONTH_BLK_COMING = 40,
    MONTH_BLK_PAST = 20,
    MONTH_BLK_TITLE_BYTES = 199,
    MONTH_BLK_SHORT_BYTES = 80
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char month_blk_arena[PAGEBLOCKS_ARENA_BYTES];
static char month_blk_lines[PAGEBLOCKS_LINES_BYTES];
static pageblocks month_blk_page;
static face_day_scratch month_blk_scratch;
static char month_blk_long_title[MONTH_BLK_TITLE_BYTES + 1];

typedef struct month_blk_env {
    face_day_stage *stage;
    const char *names[2];
    pageblocks_ask ask;
    pageblocks_asks asks;
    pageblocks_rules rules;
    may_asking asking;
    may_person person;
    uint32_t block_count;
    uint32_t due_calls;
    bool fail_coming;
    bool fail_past;
    bool fail_due;
    bool use_sixty;
    bool due_all_forty;
    uint8_t reserved[3];
} month_blk_env;

static month_blk_env month_blk_one;

static int64_t month_blk_now(void) {
    int32_t day = 0;
    (void)eutime_day_from_text(core_str_from_cstr("2027-01-16"), &day);
    return eutime_local_to_utc(day, 19 * 3600 + 20 * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

static const pageaddress_row month_blk_addresses[2] = {
    {.name = "/nights", .pattern = "/nights", .title = "Nights", .takes = 1 << PAGEADDRESS_AFTER},
    {.name = "/night/{night}", .pattern = "/night/{night}", .parent = "/nights", .title = "Night",
     .thing = "night", .takes = 1 << PAGEADDRESS_AFTER},
};

static bool month_blk_page_has(const char *name) {
    core_str_t text = {0};
    char wanted[48];
    (void)snprintf(wanted, sizeof wanted, "\"block\":\"%s\"", name);
    return clubd_screens_standard(SCREENBOOK_PAGE, core_str_from_cstr("nights"), &text) && core_str_find(text, core_str_from_cstr(wanted)) != CORE_NPOS;
}

static void month_blk_fill_long_title(void) {
    size_t pos = 0;
    while (pos + 2u < MONTH_BLK_TITLE_BYTES) {
        month_blk_long_title[pos++] = (char)0xC3;
        month_blk_long_title[pos++] = (char)0xA9;
    }
    month_blk_long_title[pos++] = 'X';
    month_blk_long_title[pos] = '\0';
}

typedef struct month_blk_fake_spec {
    int32_t start_day;
    uint32_t count;
    bool past;
    uint8_t reserved[7];
} month_blk_fake_spec;

static uint32_t month_blk_more;

static void month_blk_emit_fake(rows *builder, const void *subject) {
    const month_blk_fake_spec *spec = subject;
    char event_id[16];
    char link[24];
    char date[12];
    for (uint32_t index = 0; index < spec->count; index++) {
        int32_t day = spec->past ? spec->start_day - 1 - (int32_t)index : spec->start_day + (int32_t)index;
        size_t date_len = words_date_text(day, date, 10);
        date[date_len] = '\0';
        (void)snprintf(event_id, sizeof event_id, "%s%u", spec->past ? "p" : "c", index + 1u);
        (void)snprintf(link, sizeof link, "night:%s", date);
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(event_id));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(month_blk_long_title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, (core_str_t){.ptr = month_blk_long_title, .len = MONTH_BLK_SHORT_BYTES});
        rows_signed_data(builder, CALENDAR_VIEW_KEY_START_AT, eutime_local_to_utc(day, 22 * 3600, VENUE_CALENDAR_UTC_OFFSET_S));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(spec->past ? "completed" : "open"));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO_NIGHT, core_str_from_cstr(link));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, day);
    }
    if (month_blk_more > 0) rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, month_blk_more);
}

static void month_blk_emit_fake_due(rows *builder, const void *subject) {
    const month_blk_fake_spec *spec = subject;
    char event_id[16];
    for (uint32_t index = 0; index < spec->count; index++) {
        (void)snprintf(event_id, sizeof event_id, "c%u", index + 1u);
        rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(event_id));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, spec->start_day + (int32_t)index);
    }
}

static bool month_blk_now_cb(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const month_blk_env *env = context;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = ask->now_utc, .person = env->person};
    return true;
}

static const may_person *month_blk_asker(const month_blk_env *env, const may_asking *asking) {
    return asking->caller == MAY_CALLER_VIEWER ? &env->person : asking->person;
}

static bool month_blk_put(const char *name, uint32_t wide, pageblocks_plan *plan) {
    const screenfile_desk desk = {.program = clubd_program(), .room = plan->room, .scratch = plan->scratch};
    screenfile_ask ask = {.name = core_str_from_cstr(name), .form = wide < BLOCKPAGE_NARROW_BELOW ? SCREENFILE_NARROW : SCREENFILE_WIDE};
    if (!clubd_screens_standard(SCREENBOOK_BLOCK, ask.name, &ask.text)) return false;
    const screenfile_block *found = screenfile_block_read(&desk, &ask);
    if (found == NULL) return false;
    plan->blocks[plan->block_count] = (pageblocks_block){.key = core_str_from_cstr(plan->block_count == 0u ? "b1" : "b2"), .bound = &found->bound,
                                                         .title = core_str_from_cstr(found->row.title), .self_titled = found->row.self_titled,
                                                         .quiet = found->row.quiet, .card = found->row.card};
    plan->block_count++;
    return true;
}

static pageblocks_found month_blk_plan_cb(void *context, const pageaddress *address, const pageblocks_ask *ask,
                                          pageblocks_plan *plan) {
    const month_blk_env *env = context;
    const may_person *person = month_blk_asker(env, ask->asking);
    if (address == NULL || person == NULL || (person->flags & MAY_IS_ACTIVE) == 0) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Nights"), .as_of = core_str_from_cstr("19:20"),
                                  .person = core_str_from_cstr("Anna Example"),
                                  .owners = core_str_from_cstr("Clara Example"), .next_answered = true};
    for (uint32_t index = 0; index < env->block_count; index++) {
        if (!month_blk_put(env->names[index], ask->wide, plan)) return PAGEBLOCKS_NO_PAGE;
    }
    return PAGEBLOCKS_PAGE;
}

static const void *month_blk_state_cb(void *context, const char *name, size_t bytes) {
    month_blk_env *env = context;
    return face_day_stage_state(env->stage, name, bytes);
}

static pageblocks_state month_blk_read_sixty(const pageblocks_source *source, pageblocks_answer *answer) {
    bool is_past = json_obj_get(source->arguments, core_str_from_cstr("past")) != NULL;
    int32_t start = 0;
    (void)eutime_day_from_text(core_str_from_cstr("2027-01-16"), &start);
    month_blk_fake_spec spec = {.start_day = start, .count = is_past ? MONTH_BLK_PAST : MONTH_BLK_COMING, .past = is_past};
    rows_reply reply = {.fill = month_blk_emit_fake, .subject = &spec};
    bool whole = rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_state month_blk_read_due_forty(pageblocks_answer *answer) {
    int32_t start = 0;
    (void)eutime_day_from_text(core_str_from_cstr("2027-01-16"), &start);
    month_blk_fake_spec spec = {.start_day = start, .count = MONTH_BLK_COMING, .past = false};
    rows_reply reply = {.fill = month_blk_emit_fake_due, .subject = &spec};
    bool whole = rows_collect(&reply, answer->place, answer->capacity, &answer->bytes);
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_state month_blk_read_collect(month_blk_env *env, const pageblocks_ask *ask,
                                               const pageblocks_source *source, pageblocks_answer *answer) {
    const may_person *person = month_blk_asker(env, ask->asking);
    face_day_from from = {.context = env, .state = month_blk_state_cb, .scratch = &month_blk_scratch};
    face_day_ask day = {.look = source->look, .arguments = source->arguments, .after = source->after,
                        .now_utc = ask->now_utc, .person = person != NULL ? person->person : 0, .rows = source->rows,
                        .owner = person != NULL && (person->flags & MAY_IS_OWNER) != 0};
    face_day_answer read = {.place = answer->place, .capacity = answer->capacity};
    bool whole = face_collect_day(&from, &day, &read);
    answer->bytes = read.bytes;
    answer->before = read.before;
    answer->gone = read.gone;
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_state month_blk_read_due(month_blk_env *env, const pageblocks_ask *ask,
                                           const pageblocks_source *source, pageblocks_answer *answer) {
    env->due_calls += 1u;
    if (env->fail_due) return PAGEBLOCKS_FAILED;
    if (env->due_all_forty) return month_blk_read_due_forty(answer);
    return month_blk_read_collect(env, ask, source, answer);
}

static pageblocks_state month_blk_read_cb(void *context, const pageblocks_ask *ask, const pageblocks_source *source,
                                          pageblocks_answer *answer) {
    month_blk_env *env = context;
    if (source->look == &club_look_calendar_line_up_due) return month_blk_read_due(env, ask, source, answer);
    bool is_past = json_obj_get(source->arguments, core_str_from_cstr("past")) != NULL;
    if (is_past ? env->fail_past : env->fail_coming) return PAGEBLOCKS_FAILED;
    if (env->use_sixty) return month_blk_read_sixty(source, answer);
    return month_blk_read_collect(env, ask, source, answer);
}

static bool month_blk_leads_cb(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    const month_blk_env *env = context;
    const may_person *person = month_blk_asker(env, ask->asking);
    (void)page;
    return person != NULL && (person->flags & MAY_IS_ACTIVE) != 0;
}

static bool month_blk_add_block(month_blk_env *env, const char *name) {
    if (env->block_count >= 2u || face_day_kit_read(name, SCREENFILE_WIDE) == NULL) return false;
    env->names[env->block_count] = name;
    env->block_count += 1u;
    return true;
}

static void month_blk_begin(uint32_t wide, uint8_t flags, uint8_t caller) {
    month_blk_env *env = &month_blk_one;
    memset(env, 0, sizeof *env);
    env->stage = face_day_stage_begin();
    env->person = (may_person){.person = STAGE_ANNA, .flags = flags};
    env->ask = (pageblocks_ask){.asking = &env->asking, .address = core_str_from_cstr("/nights"),
                                .now_utc = month_blk_now(), .wide = wide};
    env->asking = (may_asking){.person = caller == MAY_CALLER_VIEWER ? NULL : &env->person,
                               .now_s = env->ask.now_utc, .caller = caller, .door = MAY_DOOR_PAGE};
    env->rules = (pageblocks_rules){.addresses = month_blk_addresses, .documents = &club_documents, .needs = &front_needs,
                                    .classes = club_class_needs, .class_words = club_class_words,
                                    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S, .address_count = 2,
                                    .viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY};
    static const pageblocks_asks_ops ops = {.now = month_blk_now_cb, .plan = month_blk_plan_cb, .read = month_blk_read_cb, .leads = month_blk_leads_cb};
    env->asks = (pageblocks_asks){.context = env, .ops = &ops, .rules = &env->rules};
}

static bool month_blk_run(void) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    core_buf_t lines;
    memset(month_blk_lines, 0, sizeof month_blk_lines);
    if (!core_buf_init(&lines, month_blk_lines, sizeof month_blk_lines)) return false;
    if (!pageblocks_open(&month_blk_page, month_blk_arena, sizeof month_blk_arena)) return false;
    if (!pageblocks_begin(&month_blk_page, &month_blk_one.ask, &month_blk_one.asks)) return false;
    for (uint32_t step = 0; step < MONTH_BLK_STEPS && turn == PAGEBLOCKS_MORE; step++) {
        turn = pageblocks_step(&month_blk_page, &lines);
    }
    pageblocks_drop(&month_blk_page);
    return turn == PAGEBLOCKS_DONE;
}

static uint32_t month_blk_count(const char *needle) {
    uint32_t count = 0;
    for (const char *spot = strstr(month_blk_lines, needle); spot != NULL; spot = strstr(spot + 1, needle)) count++;
    return count;
}

static void month_blk_check_layout(ctest_t *test) {
    CHECK_EQ_U64(test, month_blk_count("\"component\":\"Calendar\""), 1);
    const char *cal = strstr(month_blk_lines, "\"component\":\"Calendar\"");
    const char *earlier = strstr(month_blk_lines, "Earlier nights");
    CHECK(test, strstr(month_blk_lines, "\"juiSize\":\"title\"") != NULL);
    CHECK(test, cal != NULL);
    CHECK(test, earlier != NULL);
    CHECK(test, cal < earlier);
}

static void month_blk_check_nights(ctest_t *test, uint32_t wide, uint8_t flags, uint8_t caller) {
    month_blk_begin(wide, flags, caller);
    CHECK(test, month_blk_page_has("month"));
    CHECK(test, month_blk_page_has("earlier_nights"));
    CHECK(test, !month_blk_page_has("coming"));
    const screenfile_block *month = face_day_kit_read("month", SCREENFILE_WIDE);
    CHECK(test, month != NULL && face_viewer_gets_drawn(&month->drawn));
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_add_block(&month_blk_one, "earlier_nights"));
    CHECK(test, month_blk_run());
    month_blk_check_layout(test);
}

static void t_nights_shows_one_month(ctest_t *test) {
    static const uint32_t widths[2] = {390, 1200};
    static const uint8_t roles[3] = {MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_IS_ACTIVE, MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const uint8_t callers[3] = {CALL_CALLER_PERSON, CALL_CALLER_PERSON, MAY_CALLER_VIEWER};
    for (uint32_t role = 0; role < 3u; role++) {
        for (uint32_t wide_idx = 0; wide_idx < 2u; wide_idx++) {
            month_blk_check_nights(test, widths[wide_idx], roles[role], callers[role]);
        }
    }
}

static void t_a_draft_in_the_month_says_so(ctest_t *test) {
    face_day_kit *kit = face_day_kit_begin("coming");
    kit->ask.now_utc = month_blk_now();
    kit->stage->calendar.events[STAGE_TOMORROW].core.status = 0;
    CHECK(test, face_day_kit_run(kit));
    bool coming_shows_draft = face_day_kit_says("\"state\":\"draft\"");
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.stage->calendar.events[STAGE_TOMORROW].core.status = 0;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    bool month_shows_draft = strstr(month_blk_lines, "\"state\":\"draft\"") != NULL;
    CHECK(test, month_shows_draft == coming_shows_draft);
}

static void t_a_press_on_a_night_of_the_month_opens_it(ctest_t *test) {
    face_day_kit *coming_kit = face_day_kit_begin("coming");
    coming_kit->ask.now_utc = month_blk_now();
    CHECK(test, face_day_kit_run(coming_kit));
    CHECK(test, face_day_kit_says("\"to_night\":\"/night/2027-01-22\""));
    face_day_kit *past_kit = face_day_kit_begin("earlier_nights");
    past_kit->ask.now_utc = month_blk_now();
    CHECK(test, face_day_kit_run(past_kit));
    CHECK(test, face_day_kit_says("\"to_night\":\"/night/2027-01-14\""));
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "\"to\":\"/night/2027-01-22\"") != NULL);
    CHECK(test, strstr(month_blk_lines, "\"to\":\"/night/2027-01-14\"") != NULL);
}

static bool month_blk_says(const char *words) {
    return strstr(month_blk_lines, words) != NULL;
}

static void month_blk_check_no_coming(ctest_t *test) {
    CHECK(test, month_blk_says("\"coming\":null") && month_blk_says("\"coming_cut\":null"));
    CHECK(test, month_blk_says("\"unknown\":\"The coming nights could not be read just now.\""));
    CHECK(test, month_blk_says("\"past\":\"whole\""));
}

static void t_a_failed_read_of_either_is_said(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.fail_coming = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    month_blk_check_no_coming(test);
    month_blk_one.fail_coming = false;
    month_blk_one.fail_past = true;
    CHECK(test, month_blk_run());
    CHECK(test, month_blk_says("\"past\":\"unread\"") && !month_blk_says("\"coming\":null"));
    month_blk_one.fail_coming = true;
    CHECK(test, month_blk_run());
    CHECK(test, month_blk_says("could not be read just now.") && !month_blk_says("\"coming\":0"));
}

static void t_sixty_entries_fit_the_page(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strlen(month_blk_lines) > 0);
    CHECK(test, month_blk_says("\"coming\":40,\"coming_cut\":false"));
    CHECK(test, strstr(month_blk_lines, "\"component\":\"Calendar\"") != NULL);
    CHECK(test, strstr(month_blk_lines, month_blk_long_title) != NULL);
}

static void t_more_nights_than_the_reads_gave_are_said(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_more = 1;
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month") && month_blk_run());
    CHECK(test, month_blk_says("\"coming\":40,\"coming_cut\":true"));
    CHECK(test, month_blk_says("\"past\":\"cut\""));
    month_blk_more = 0;
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month") && month_blk_run());
    CHECK(test, month_blk_says("\"coming\":40,\"coming_cut\":false"));
    CHECK(test, month_blk_says("\"past\":\"whole\""));
}

static void t_nothing_at_all(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, month_blk_says("\"coming\":0,\"coming_cut\":false"));
    CHECK(test, month_blk_says("\"today_day\":\"2027-01-16\",\"chosen_day\":\"2027-01-16\""));
    CHECK(test, month_blk_says("\"past\":\"whole\"") && !month_blk_says("\"night_day\":\""));
}

static void t_a_login_without_the_right_sees_no_month(ctest_t *test) {
    month_blk_begin(390, 0, CALL_CALLER_PERSON);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    (void)month_blk_run();
    CHECK(test, strstr(month_blk_lines, "Velvet Hour") == NULL);
    CHECK(test, strstr(month_blk_lines, "nights to come") == NULL);
    CHECK(test, strstr(month_blk_lines, "\"component\":\"Calendar\"") == NULL);
    month_blk_one.asking.person = NULL;
    (void)month_blk_run();
    CHECK(test, strstr(month_blk_lines, "Velvet Hour") == NULL);
    CHECK(test, strstr(month_blk_lines, "\"component\":\"Calendar\"") == NULL);
}

static void month_blk_check_no_due(ctest_t *test, uint8_t flags, uint8_t caller) {
    month_blk_begin(390, flags, caller);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK_EQ_U64(test, month_blk_one.due_calls, 0);
    CHECK(test, month_blk_says("\"due\":null") && !month_blk_says("\"due\":true"));
}

static void t_owner_sees_line_up_missing_staff_and_viewer_do_not(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK_EQ_U64(test, month_blk_one.due_calls, 1);
    CHECK(test, month_blk_says("\"due\":true"));
    CHECK(test, !month_blk_says("\"due\":null") && !month_blk_says("\"due\":0"));
    month_blk_check_no_due(test, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_check_no_due(test, MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_CALLER_VIEWER);
}

static void t_failed_due_read_marks_nothing_and_says_some(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    month_blk_one.fail_due = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK_EQ_U64(test, month_blk_one.due_calls, 1);
    CHECK(test, !month_blk_says("\"due\":true") && month_blk_says("\"due\":null"));
    CHECK(test, strstr(month_blk_lines, "Some of this could not be read just now.") != NULL);
}

static void t_forty_missing_line_ups_fit_the_page(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    month_blk_one.due_all_forty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, month_blk_says("\"due\":40"));
    CHECK(test, month_blk_says("\"due\":true"));
}

static void month_blk_line_ups_written(void) {
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_texts(event, &face_day_stage_plain);
}

static void month_blk_tomorrow_gone(void) {
    face_day_stage_remove(STAGE_TOMORROW);
}

static void month_blk_tomorrow_draft(void) {
    month_blk_one.stage->calendar.events[STAGE_TOMORROW].core.status = 0;
}

static bool month_blk_after(uint8_t flags, uint8_t caller, void (*change)(void)) {
    month_blk_begin(390, flags, caller);
    if (change != NULL) change();
    return month_blk_add_block(&month_blk_one, "month") && month_blk_run();
}

static bool month_blk_same(uint8_t flags, uint8_t caller, void (*change)(void), void (*other)(void)) {
    static char before[sizeof month_blk_lines];
    if (!month_blk_after(flags, caller, change)) return false;
    memcpy(before, month_blk_lines, sizeof before);
    return month_blk_after(flags, caller, other) && strcmp(before, month_blk_lines) == 0;
}

static void t_only_an_owner_can_tell_that_a_line_up_is_missing(ctest_t *test) {
    CHECK(test, month_blk_same(MAY_IS_ACTIVE, CALL_CALLER_PERSON, NULL, month_blk_line_ups_written));
    CHECK(test, month_blk_same(MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_CALLER_VIEWER, NULL, month_blk_line_ups_written));
    CHECK(test, !month_blk_same(MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON, NULL, month_blk_line_ups_written));
}

static void t_nobody_can_tell_that_a_draft_waits(ctest_t *test) {
    CHECK(test, month_blk_same(MAY_IS_ACTIVE, CALL_CALLER_PERSON, month_blk_tomorrow_gone, month_blk_tomorrow_draft));
    CHECK(test, month_blk_same(MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_CALLER_VIEWER, month_blk_tomorrow_gone, month_blk_tomorrow_draft));
    CHECK(test, !month_blk_same(MAY_IS_ACTIVE, CALL_CALLER_PERSON, NULL, month_blk_tomorrow_draft));
}

CTEST_SUITE("face_month_blocks",
            {"nights_shows_one_month", t_nights_shows_one_month},
            {"a_draft_in_the_month_says_so", t_a_draft_in_the_month_says_so},
            {"a_press_on_a_night_of_the_month_opens_it", t_a_press_on_a_night_of_the_month_opens_it},
            {"a_failed_read_of_either_is_said", t_a_failed_read_of_either_is_said},
            {"sixty_entries_fit_the_page", t_sixty_entries_fit_the_page},
            {"more_nights_than_the_reads_gave_are_said", t_more_nights_than_the_reads_gave_are_said},
            {"nothing_at_all", t_nothing_at_all},
            {"a_login_without_the_right_sees_no_month", t_a_login_without_the_right_sees_no_month},
            {"owner_sees_line_up_missing_staff_and_viewer_do_not", t_owner_sees_line_up_missing_staff_and_viewer_do_not},
            {"failed_due_read_marks_nothing_and_says_some", t_failed_due_read_marks_nothing_and_says_some},
            {"forty_missing_line_ups_fit_the_page", t_forty_missing_line_ups_fit_the_page},
            {"only_an_owner_can_tell_that_a_line_up_is_missing", t_only_an_owner_can_tell_that_a_line_up_is_missing},
            {"nobody_can_tell_that_a_draft_waits", t_nobody_can_tell_that_a_draft_waits})
