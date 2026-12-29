#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/face_day_words.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/screens/screens_blocks.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/screenmerge/screenmerge.h"
#include "lib/view/words/words.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum {
    MONTH_BLK_STEPS = 200,
    MONTH_BLK_SHEET_BYTES = 1024,
    MONTH_BLK_COMING = 40,
    MONTH_BLK_PAST = 20,
    MONTH_BLK_TITLE_BYTES = 199
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char month_blk_arena[PAGEBLOCKS_ARENA_BYTES];
static char month_blk_lines[PAGEBLOCKS_LINES_BYTES];
static pageblocks month_blk_page;
static screenmerge_room month_blk_room;
static screenmerge_page month_blk_laid;
static face_day_scratch month_blk_scratch;
static char month_blk_long_title[MONTH_BLK_TITLE_BYTES + 1];

typedef struct month_blk_env {
    face_day_stage *stage;
    pageblocks_part parts[2];
    pageblocks_bound bounds[2];
    pageblocks_block blocks[2];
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

static bool month_blk_sees(const void *person, const screenblock_need *need) {
    const may_person *asker = person;
    if (asker == NULL || (asker->flags & MAY_IS_ACTIVE) == 0) return false;
    return need->kind == SCREENBLOCK_BASIC || need->kind == SCREENBLOCK_OWN ||
           (need->kind == SCREENBLOCK_OWNER && (asker->flags & MAY_IS_OWNER) != 0);
}

static const screenblock_page *month_blk_page_named(const char *name) {
    for (size_t index = 0; index < screens_blocks.page_count; index++) {
        if (strcmp(screens_blocks.pages[index].name, name) == 0) return &screens_blocks.pages[index];
    }
    return NULL;
}

static bool month_blk_lay(const char *sheet) {
    screenmerge_input input = {
        .table = &screens_blocks,
        .page = month_blk_page_named("nights"),
        .club_sheet = core_str_from_cstr(sheet),
        .sheet_max = MONTH_BLK_SHEET_BYTES,
        .asker = {.person = &month_blk_one.person, .sees = month_blk_sees},
    };
    return input.page != NULL && screenmerge_lay(&month_blk_laid, &input, &month_blk_room);
}

static bool month_blk_laid_has(const char *name) {
    for (uint8_t index = 0; index < month_blk_laid.count; index++) {
        core_str_t entry = screensheet_name_text(&month_blk_laid.blocks[index].name);
        if (core_str_eq(entry, core_str_from_cstr(name))) return true;
    }
    return false;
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
        rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, core_str_from_cstr(event_id));
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(event_id));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(month_blk_long_title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_str_from_cstr("22:00"));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(spec->past ? "completed" : "open"));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr(spec->past ? "Over" : ""));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO, core_str_from_cstr(link));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)day);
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
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)(spec->start_day + (int32_t)index));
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

static pageblocks_found month_blk_plan_cb(void *context, const pageaddress *address, const pageblocks_ask *ask,
                                          pageblocks_plan *plan) {
    const month_blk_env *env = context;
    const may_person *person = month_blk_asker(env, ask->asking);
    if (address == NULL || person == NULL || (person->flags & MAY_IS_ACTIVE) == 0) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Nights"), .as_of = core_str_from_cstr("19:20"),
                                  .person = core_str_from_cstr("Anna Example"),
                                  .owners = core_str_from_cstr("Clara Example"), .next_answered = true};
    for (uint32_t index = 0; index < env->block_count; index++) {
        plan->blocks[index] = env->blocks[index];
        plan->blocks[index].bound = &env->bounds[index];
    }
    plan->block_count = env->block_count;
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
    core_arena_t arena;
    const screenblock_row *row = face_day_kit_row(name);
    const screenblock_drawn *drawn = face_day_kit_drawn(name);
    uint32_t place = env->block_count;
    if (place >= 2u || row == NULL || drawn == NULL) return false;
    if (!core_arena_init(&arena, month_blk_arena, sizeof month_blk_arena)) return false;
    env->parts[place] = (pageblocks_part){.drawn = drawn,
                                          .words = strcmp(name, "earlier_nights") == 0 ? face_words_earlier : face_words_night,
                                          .settings = row->settings,
                                          .setting_count = row->setting_count};
    if (!pageblocks_bind(&env->bounds[place], &env->parts[place], &club_documents, &arena)) return false;
    env->blocks[place] = (pageblocks_block){.key = core_str_from_cstr(place == 0u ? "b1" : "b2"),
                                            .title = core_str_from_cstr(row->title),
                                            .self_titled = row->self_titled, .quiet = row->quiet, .card = row->card};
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
    env->asks = (pageblocks_asks){.context = env, .rules = &env->rules, .now = month_blk_now_cb,
                                  .plan = month_blk_plan_cb, .read = month_blk_read_cb, .leads = month_blk_leads_cb};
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
    CHECK(test, month_blk_lay(""));
    CHECK(test, month_blk_laid_has("month"));
    CHECK(test, month_blk_laid_has("earlier_nights"));
    CHECK(test, !month_blk_laid_has("coming"));
    CHECK(test, face_viewer_gets("month"));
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
    bool coming_shows_draft = face_day_kit_says("Draft, not public");
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.stage->calendar.events[STAGE_TOMORROW].core.status = 0;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    bool month_shows_draft = strstr(month_blk_lines, "Draft, not public") != NULL;
    CHECK(test, month_shows_draft == coming_shows_draft);
}

static void t_an_arranged_page_keeps_coming(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    CHECK(test, month_blk_lay("order month earlier_nights coming\nadded coming"));
    CHECK(test, month_blk_laid_has("month"));
    CHECK(test, month_blk_laid_has("earlier_nights"));
    CHECK(test, month_blk_laid_has("coming"));
}

static void t_a_press_on_a_night_of_the_month_opens_it(ctest_t *test) {
    face_day_kit *coming_kit = face_day_kit_begin("coming");
    coming_kit->ask.now_utc = month_blk_now();
    CHECK(test, face_day_kit_run(coming_kit));
    CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-22\""));
    face_day_kit *past_kit = face_day_kit_begin("earlier_nights");
    past_kit->ask.now_utc = month_blk_now();
    CHECK(test, face_day_kit_run(past_kit));
    CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-14\""));
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "\"to\":\"/night/2027-01-22\"") != NULL);
    CHECK(test, strstr(month_blk_lines, "\"to\":\"/night/2027-01-14\"") != NULL);
}

static void t_a_failed_read_of_either_is_said(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.fail_coming = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "The coming nights could not be read just now.") != NULL);
    CHECK(test, strstr(month_blk_lines, "The earlier nights could not be read just now.") == NULL);
    month_blk_one.fail_coming = false;
    month_blk_one.fail_past = true;
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "The earlier nights could not be read just now.") != NULL);
    month_blk_one.fail_coming = true;
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "could not be read just now.") != NULL);
    CHECK(test, strstr(month_blk_lines, "No nights to come") == NULL);
}

static void t_sixty_entries_fit_the_page(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strlen(month_blk_lines) > 0);
    CHECK(test, strstr(month_blk_lines, "40 nights to come") != NULL);
    CHECK(test, strstr(month_blk_lines, "\"component\":\"Calendar\"") != NULL);
    CHECK(test, strstr(month_blk_lines, month_blk_long_title) != NULL || strstr(month_blk_lines, "cut") != NULL);
}

static void t_more_nights_than_the_reads_gave_are_said(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_more = 1;
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month") && month_blk_run());
    CHECK(test, strstr(month_blk_lines, "\"headline\":\"More than 40 nights to come\"") != NULL);
    CHECK(test, strstr(month_blk_lines, "Older nights may be missing.") != NULL);
    month_blk_more = 0;
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month") && month_blk_run());
    CHECK(test, strstr(month_blk_lines, "\"headline\":\"40 nights to come\"") != NULL);
    CHECK(test, strstr(month_blk_lines, "Older nights may be missing.") == NULL);
}

static void t_nothing_at_all(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) face_day_stage_remove(event);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "No nights to come") != NULL);
    CHECK(test, strstr(month_blk_lines, "\"2027-01-16\"") != NULL);
    CHECK(test, strstr(month_blk_lines, "No event on this day.") != NULL);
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
    CHECK(test, strstr(month_blk_lines, "Line-up missing") == NULL);
    CHECK(test, strstr(month_blk_lines, "need you") == NULL);
    CHECK(test, strstr(month_blk_lines, "needs you") == NULL);
}

static void t_owner_sees_line_up_missing_staff_and_viewer_do_not(ctest_t *test) {
    bool has_need = false;
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK_EQ_U64(test, month_blk_one.due_calls, 1);
    CHECK(test, strstr(month_blk_lines, "Line-up missing") != NULL);
    CHECK(test, strstr(month_blk_lines, "\"juiTone\":\"warning\"") != NULL);
    has_need = strstr(month_blk_lines, "need you") != NULL || strstr(month_blk_lines, "needs you") != NULL;
    CHECK(test, has_need);
    month_blk_check_no_due(test, MAY_IS_ACTIVE, CALL_CALLER_PERSON);
    month_blk_check_no_due(test, MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_CALLER_VIEWER);
}

static void t_failed_due_read_marks_nothing_and_says_some(ctest_t *test) {
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    month_blk_one.fail_due = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK_EQ_U64(test, month_blk_one.due_calls, 1);
    CHECK(test, strstr(month_blk_lines, "Line-up missing") == NULL);
    CHECK(test, strstr(month_blk_lines, "Some of this could not be read just now.") != NULL);
}

static void t_forty_missing_line_ups_fit_the_page(ctest_t *test) {
    month_blk_fill_long_title();
    month_blk_begin(390, MAY_IS_ACTIVE | MAY_IS_OWNER, CALL_CALLER_PERSON);
    month_blk_one.use_sixty = true;
    month_blk_one.due_all_forty = true;
    CHECK(test, month_blk_add_block(&month_blk_one, "month"));
    CHECK(test, month_blk_run());
    CHECK(test, strstr(month_blk_lines, "40 need you") != NULL);
    CHECK(test, strstr(month_blk_lines, "Line-up missing") != NULL);
}

CTEST_SUITE("face_month_blocks",
            {"nights_shows_one_month", t_nights_shows_one_month},
            {"a_draft_in_the_month_says_so", t_a_draft_in_the_month_says_so},
            {"an_arranged_page_keeps_coming", t_an_arranged_page_keeps_coming},
            {"a_press_on_a_night_of_the_month_opens_it", t_a_press_on_a_night_of_the_month_opens_it},
            {"a_failed_read_of_either_is_said", t_a_failed_read_of_either_is_said},
            {"sixty_entries_fit_the_page", t_sixty_entries_fit_the_page},
            {"more_nights_than_the_reads_gave_are_said", t_more_nights_than_the_reads_gave_are_said},
            {"nothing_at_all", t_nothing_at_all},
            {"a_login_without_the_right_sees_no_month", t_a_login_without_the_right_sees_no_month},
            {"owner_sees_line_up_missing_staff_and_viewer_do_not", t_owner_sees_line_up_missing_staff_and_viewer_do_not},
            {"failed_due_read_marks_nothing_and_says_some", t_failed_due_read_marks_nothing_and_says_some},
            {"forty_missing_line_ups_fit_the_page", t_forty_missing_line_ups_fit_the_page})
