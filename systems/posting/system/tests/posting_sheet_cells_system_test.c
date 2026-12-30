#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"

enum {
    CELLS_TELEGRAM = 1,
    CELLS_VIBER = 2,
    CELLS_GOOGLE = 3,
    CELLS_FACEBOOK = 4,
    CELLS_INSTAGRAM = 5,
    CELLS_SERVICES = 6,
    CELLS_STEPS = 3,
    CELLS_WRITTEN = 1,
    CELLS_LIVE = 2,
    CELLS_KINDS = 4,
    CELLS_ROUNDS = 3,
    CELLS_SOON = POSTING_BENCH_START_UTC + 600,
    CELLS_START = APPROVAL_KIT_START + 5 * 86400,
    CELLS_HOUR = 9,
    CELLS_OTHER_HOUR = 18,
    CELLS_WAIT_S = 18000,
    CELLS_WAITS = 18
};

enum { CELLS_NEW_EVENT = 1, CELLS_NEW_WRITTEN = 2, CELLS_LIVE_EVENT = 4, CELLS_LIVE_WRITTEN = 8, CELLS_EVENT = 5, CELLS_ONLINE = 12, CELLS_ALL = 15 };

typedef struct cells_row {
    const char *what;
    void (*change)(ctest_t *test, uint8_t channel);
    uint8_t ends;
    uint8_t by_itself;
    uint8_t names_week;
    uint8_t reserved[5];
} cells_row;

typedef struct cells_case {
    uint16_t flags;
    uint8_t channel;
    uint8_t kind;
    uint8_t in_period;
    uint8_t reserved[3];
} cells_case;

static const char CELLS_PICTURE[] = "https://media.example.test/poster.jpg";
static const char CELLS_OTHER[] = "https://media.example.test/other.jpg";
static const char *const CELLS_NAMES[] = {"poster"};
static const uint16_t CELLS_RIGHTS[] = {SHEET_KIT_CAN, 0};

static const char *const CELLS_ANSWERS[CELLS_SERVICES][CELLS_STEPS] = {
    [CELLS_TELEGRAM] = {"{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}"},
    [CELLS_GOOGLE] = {"{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}"},
    [CELLS_FACEBOOK] = {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}"},
    [CELLS_INSTAGRAM] = {"{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}", "{\"id\":\"container1\"}",
                         "{\"id\":\"media99\"}"},
};

static char cells_before[SHEET_KIT_TEXT];
static char cells_after[SHEET_KIT_TEXT];
static cells_case cells_now;

static uint16_t cells_flags(uint8_t channel, uint16_t flags) {
    return channel == CELLS_INSTAGRAM ? (uint16_t)(flags | EDITORIAL_CHAN_TWO_STEP | EDITORIAL_CHAN_HAS_ALBUM) : flags;
}

static void cells_rights(ctest_t *test, uint8_t channel, uint16_t flags) {
    sheet_kit_set_channel(test, channel, (e2e_chan_spec){.mode = 1, .service = channel, .flags = cells_flags(channel, flags), .image_max = 4});
}

static void cells_edit(ctest_t *test, uint8_t channel) {
    cells_rights(test, channel, cells_now.flags ^ EDITORIAL_CHAN_CAN_EDIT);
}

static void cells_delete(ctest_t *test, uint8_t channel) {
    cells_rights(test, channel, cells_now.flags ^ EDITORIAL_CHAN_CAN_DELETE);
}

static void cells_picture(ctest_t *test, uint8_t channel) {
    if ((cells_now.kind & CELLS_WRITTEN) != 0) sheet_kit_done(test, composed_kit_picture(CELLS_OTHER));
    else sheet_kit_picture(test, channel);
}

static void cells_language(ctest_t *test, uint8_t channel) {
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, channel, "de"));
}

static void cells_nothing(ctest_t *test, uint8_t channel) {
    (void)test;
    (void)channel;
}

static void cells_batch_on(ctest_t *test, uint8_t channel) {
    sheet_kit_batch(test, channel, 1);
}

static void cells_batch_off(ctest_t *test, uint8_t channel) {
    sheet_kit_batch(test, channel, 0);
}

static void cells_other_hour(ctest_t *test, uint8_t channel) {
    sheet_kit_rhythm(test, channel, CELLS_OTHER_HOUR);
}

static const cells_row CELLS_ROWS[] = {
    {.what = "nothing", .change = cells_nothing, .ends = 0},
    {.what = "nothing, week rule", .change = cells_nothing, .ends = 0, .by_itself = 1},
    {.what = "week rule switched on", .change = cells_batch_on, .ends = CELLS_ALL},
    {.what = "week rule switched off", .change = cells_batch_off, .ends = CELLS_ALL, .by_itself = 1},
    {.what = "hour of the week rule", .change = cells_other_hour, .ends = CELLS_NEW_EVENT | CELLS_NEW_WRITTEN, .by_itself = 1},
    {.what = "week rule, now by hand", .change = sheet_kit_mode, .ends = CELLS_ALL, .by_itself = 1},
    {.what = "event hidden", .change = sheet_kit_hidden, .ends = CELLS_ALL, .names_week = 1},
    {.what = "event over", .change = sheet_kit_over, .ends = CELLS_EVENT},
    {.what = "chat", .change = sheet_kit_chat, .ends = CELLS_ALL},
    {.what = "name of the channel", .change = sheet_kit_name, .ends = CELLS_ALL},
    {.what = "bot", .change = sheet_kit_bot, .ends = CELLS_ALL},
    {.what = "edit right", .change = cells_edit, .ends = CELLS_ONLINE},
    {.what = "delete right", .change = cells_delete, .ends = 0},
    {.what = "picture", .change = cells_picture, .ends = CELLS_ALL},
    {.what = "start", .change = posting_sheet_kit_start, .ends = CELLS_ALL, .names_week = 1},
    {.what = "end", .change = sheet_kit_end, .ends = CELLS_ALL, .names_week = 1},
    {.what = "title", .change = sheet_kit_title, .ends = CELLS_ALL, .names_week = 1},
    {.what = "brand", .change = sheet_kit_brand, .ends = CELLS_EVENT},
    {.what = "button address", .change = sheet_kit_button, .ends = CELLS_EVENT},
    {.what = "page of the event", .change = sheet_kit_slug, .ends = CELLS_EVENT},
    {.what = "language of the rule", .change = cells_language, .ends = 0},
    {.what = "story", .change = sheet_kit_story, .ends = CELLS_ALL},
    {.what = "time zone", .change = sheet_kit_zone, .ends = CELLS_ALL},
    {.what = "text", .change = sheet_kit_text, .ends = CELLS_ALL},
};

static e2e_post_spec cells_spec(void) {
    return (e2e_post_spec){.num = APPROVAL_KIT_EVENT, .channel = cells_now.channel, .mode = 1, .has_image = 1, .image_count = 1, .variants = CELLS_NAMES,
                           .text = "Come and dance", .event_after_s = CELLS_START - POSTING_BENCH_START_UTC};
}

static void cells_goes_live(ctest_t *test) {
    e2e_post_spec spec = cells_spec();
    spec.due_utc = CELLS_SOON;
    if ((cells_now.kind & CELLS_WRITTEN) != 0) composed_kit_schedule(test, CELLS_SOON);
    else sheet_kit_done(test, e2e_schedule_to_due(approval_kit_bench(), &spec));
    for (uint32_t step = 0; step < CELLS_STEPS && CELLS_ANSWERS[cells_now.channel][step] != NULL; step++) {
        approval_kit_run_to_call(test);
        approval_kit_answer(test, CELLS_ANSWERS[cells_now.channel][step]);
    }
    for (uint32_t round = 0; round < CELLS_ROUNDS; round++) approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and dance till late\""));
    CHECK(test, posting_book_online(posting_bench_content(approval_kit_bench())->pubs, approval_kit_post()->post_id) != NULL);
}

static void cells_draft(ctest_t *test) {
    const e2e_post_spec spec = cells_spec();
    if ((cells_now.kind & CELLS_WRITTEN) != 0) {
        composed_kit_draft_for(test, cells_now.channel, CELLS_START);
        sheet_kit_done(test, composed_kit_picture(CELLS_PICTURE));
    } else if ((cells_now.kind & CELLS_LIVE) == 0) {
        sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
    }
}

static void cells_open(ctest_t *test, const cells_row *row) {
    approval_kit_open(test, cells_now.channel, cells_flags(cells_now.channel, SHEET_KIT_CAN));
    sheet_kit_starts_at(test, CELLS_START);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, cells_now.channel, "en"));
    sheet_kit_image(test, CELLS_PICTURE);
    sheet_kit_rhythm(test, cells_now.channel, CELLS_HOUR);
    cells_draft(test);
    if ((cells_now.kind & CELLS_LIVE) != 0) cells_goes_live(test);
    cells_rights(test, cells_now.channel, cells_now.flags);
    if (row->by_itself != 0) sheet_kit_batch(test, cells_now.channel, 1);
}

static bool cells_can_go_out(void) {
    return cells_now.channel != CELLS_GOOGLE || (cells_now.kind & CELLS_WRITTEN) == 0;
}

static bool cells_corrects(void) {
    return (cells_now.kind & CELLS_LIVE) != 0;
}

static bool cells_stays(void) {
    return cells_corrects() && (cells_now.channel == CELLS_INSTAGRAM || (cells_now.flags & EDITORIAL_CHAN_CAN_EDIT) == 0);
}

static uint32_t cells_sends(void) {
    if (!cells_can_go_out()) return 0;
    return cells_stays() ? 0u : 1u;
}

static void cells_sheet_said(ctest_t *test, const cells_row *row) {
    const char *said = row->by_itself != 0 ? "after approve: it goes out by itself on " : "after approve: it still has to be scheduled\n";
    if (cells_corrects()) said = "after approve: the change goes out by itself at once\n";
    if (cells_stays()) said = "after approve: Simple changes nothing online, a person has to change the post there: ";
    CHECK(test, !cells_can_go_out() || strstr(cells_before, said) != NULL);
}

static void cells_wait(ctest_t *test) {
    approval_kit_run_to_call(test);
    for (uint32_t round = 0; round < CELLS_WAITS; round++) {
        sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, CELLS_WAIT_S));
        sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), 1));
    }
}

static void cells_go(ctest_t *test, const cells_row *row, bool ends) {
    const uint32_t calls = approval_kit_calls();
    const bool goes_alone = cells_corrects() || row->by_itself != 0;
    if (row->by_itself != 0 || row->change == cells_batch_on || row->change == cells_nothing) cells_wait(test);
    else approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls() - calls, ends || !goes_alone ? 0u : cells_sends());
    (void)approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"");
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls() - calls, ends ? 0u : cells_sends());
}

static bool cells_ends(const cells_row *row) {
    const bool is_batch = row->change == cells_batch_on || row->change == cells_batch_off;
    if (is_batch && cells_corrects()) return false;
    if (row->change == sheet_kit_mode && cells_stays() && cells_now.flags != 0) return false;
    return (row->ends & (1u << cells_now.kind)) != 0;
}

static bool cells_week_line_says(char *sheet, const char *words) {
    char *line = strstr(sheet, "\nweek: ");
    char *end = line == NULL ? NULL : strchr(line + 1, '\n');
    const char *said = line == NULL ? NULL : strstr(line, words);
    if (end == NULL) return false;
    const bool is_there = said != NULL && said < end;
    memmove(line, end, strlen(end) + 1u);
    return is_there;
}

static void cells_only_the_week_line(ctest_t *test, const cells_row *row) {
    static const char CHANGED[] = " Changed since this text was written or approved: ";
    if (row->names_week == 0 || (cells_now.kind & CELLS_WRITTEN) == 0) return;
    CHECK(test, !cells_week_line_says(cells_before, CHANGED));
    CHECK(test, cells_week_line_says(cells_after, CHANGED));
    CHECK_EQ_STR(test, cells_after, cells_before);
}

static void cells_check(ctest_t *test, const cells_row *row) {
    const bool ends = cells_ends(row);
    char old[SHEET_KIT_HEX + 1] = {0};
    cells_open(test, row);
    sheet_kit_read(test, cells_before);
    cells_sheet_said(test, row);
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
    row->change(test, cells_now.channel);
    sheet_kit_read(test, cells_after);
    CHECK_EQ_STR(test, memcmp(old, sheet_kit_hash(), SHEET_KIT_HEX) != 0 ? row->what : "", ends ? row->what : "");
    CHECK(test, ends || row->change == sheet_kit_mode || strcmp(cells_before, cells_after) == 0);
    cells_only_the_week_line(test, row);
    CHECK(test, sheet_kit_give_back(test, old, cells_now.in_period != 0) != ends);
    cells_go(test, row, ends);
}

static bool cells_happens(void) {
    if ((cells_now.kind & CELLS_LIVE) == 0) return true;
    return CELLS_ANSWERS[cells_now.channel][0] != NULL && cells_can_go_out();
}

static void cells_of(ctest_t *test, uint8_t channel, uint8_t in_period, uint8_t live) {
    for (uint32_t index = 0; index < 2u * CELLS_KINDS; index++) {
        if ((index / 2u & CELLS_LIVE) != live) continue;
        cells_now = (cells_case){.flags = CELLS_RIGHTS[index % 2u], .channel = channel, .kind = (uint8_t)(index / 2u), .in_period = in_period};
        if (!cells_happens()) continue;
        for (size_t row = 0; row < sizeof CELLS_ROWS / sizeof CELLS_ROWS[0]; row++) cells_check(test, &CELLS_ROWS[row]);
    }
}

static void t_cells_telegram_new_approve(ctest_t *test) {
    cells_of(test, CELLS_TELEGRAM, 0, 0);
}

static void t_cells_telegram_new_approve_period(ctest_t *test) {
    cells_of(test, CELLS_TELEGRAM, 1, 0);
}

static void t_cells_telegram_live_approve(ctest_t *test) {
    cells_of(test, CELLS_TELEGRAM, 0, CELLS_LIVE);
}

static void t_cells_telegram_live_approve_period(ctest_t *test) {
    cells_of(test, CELLS_TELEGRAM, 1, CELLS_LIVE);
}

static void t_cells_viber_new_approve(ctest_t *test) {
    cells_of(test, CELLS_VIBER, 0, 0);
}

static void t_cells_viber_new_approve_period(ctest_t *test) {
    cells_of(test, CELLS_VIBER, 1, 0);
}

static void t_cells_google_new_approve(ctest_t *test) {
    cells_of(test, CELLS_GOOGLE, 0, 0);
}

static void t_cells_google_new_approve_period(ctest_t *test) {
    cells_of(test, CELLS_GOOGLE, 1, 0);
}

static void t_cells_google_live_approve(ctest_t *test) {
    cells_of(test, CELLS_GOOGLE, 0, CELLS_LIVE);
}

static void t_cells_google_live_approve_period(ctest_t *test) {
    cells_of(test, CELLS_GOOGLE, 1, CELLS_LIVE);
}

static void t_cells_facebook_new_approve(ctest_t *test) {
    cells_of(test, CELLS_FACEBOOK, 0, 0);
}

static void t_cells_facebook_new_approve_period(ctest_t *test) {
    cells_of(test, CELLS_FACEBOOK, 1, 0);
}

static void t_cells_facebook_live_approve(ctest_t *test) {
    cells_of(test, CELLS_FACEBOOK, 0, CELLS_LIVE);
}

static void t_cells_facebook_live_approve_period(ctest_t *test) {
    cells_of(test, CELLS_FACEBOOK, 1, CELLS_LIVE);
}

static void t_cells_instagram_new_approve(ctest_t *test) {
    cells_of(test, CELLS_INSTAGRAM, 0, 0);
}

static void t_cells_instagram_new_approve_period(ctest_t *test) {
    cells_of(test, CELLS_INSTAGRAM, 1, 0);
}

static void t_cells_instagram_live_approve(ctest_t *test) {
    cells_of(test, CELLS_INSTAGRAM, 0, CELLS_LIVE);
}

static void t_cells_instagram_live_approve_period(ctest_t *test) {
    cells_of(test, CELLS_INSTAGRAM, 1, CELLS_LIVE);
}

CTEST_SUITE("posting_sheet_cells_system",
            {"telegram_new_approve", t_cells_telegram_new_approve},
            {"telegram_new_approve_period", t_cells_telegram_new_approve_period},
            {"telegram_live_approve", t_cells_telegram_live_approve},
            {"telegram_live_approve_period", t_cells_telegram_live_approve_period},
            {"viber_new_approve", t_cells_viber_new_approve},
            {"viber_new_approve_period", t_cells_viber_new_approve_period},
            {"google_new_approve", t_cells_google_new_approve},
            {"google_new_approve_period", t_cells_google_new_approve_period},
            {"google_live_approve", t_cells_google_live_approve},
            {"google_live_approve_period", t_cells_google_live_approve_period},
            {"facebook_new_approve", t_cells_facebook_new_approve},
            {"facebook_new_approve_period", t_cells_facebook_new_approve_period},
            {"facebook_live_approve", t_cells_facebook_live_approve},
            {"facebook_live_approve_period", t_cells_facebook_live_approve_period},
            {"instagram_new_approve", t_cells_instagram_new_approve},
            {"instagram_new_approve_period", t_cells_instagram_new_approve_period},
            {"instagram_live_approve", t_cells_instagram_live_approve},
            {"instagram_live_approve_period", t_cells_instagram_live_approve_period})
