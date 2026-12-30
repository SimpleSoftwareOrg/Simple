#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"

enum { LINE_BYTES = 1024, NO_LINE = INT32_MAX, ISSUE = 576, MOST = 99999999 };

static screen_run_scratch room;
static char line[LINE_BYTES];

static core_str_t action(const char *name, const char *surface, const char *context) {
    core_buf_t text;
    (void)core_buf_init(&text, line, sizeof line);
    core_buf_put_str(&text, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\""));
    core_buf_put_str(&text, core_str_from_cstr(name));
    core_buf_put_str(&text, core_str_from_cstr("\",\"surfaceId\":\""));
    core_buf_put_str(&text, core_str_from_cstr(surface));
    core_buf_put_str(&text, core_str_from_cstr("\",\"sourceComponentId\":\"issue_start:3\",\"timestamp\":"
                                               "\"1970-01-01T00:00:01.000Z\",\"context\":"));
    core_buf_put_str(&text, core_str_from_cstr(context));
    core_buf_put_str(&text, core_str_from_cstr("}}"));
    return core_buf_str(&text);
}

static uint8_t verb_of(const char *name, const char *surface) {
    run_asked asked = {.verb = UINT8_MAX};
    run_start_asked start;
    if (screen_run_read_start(&room, action(name, surface, "{}"), &start)) return RUN_VERB_START;
    return screen_run_read(&room, action(name, surface, "{}"), &asked) ? asked.verb : SCREEN_RUN_NONE;
}

static uint32_t issue_of(const char *context) {
    run_start_asked asked;
    return screen_run_read_start(&room, action("start", "run", context), &asked) ? asked.issue : NO_LINE;
}

static void t_every_action_has_its_verb(ctest_t *test) {
    CHECK_EQ_U64(test, verb_of("start", "run"), RUN_VERB_START);
    CHECK_EQ_U64(test, verb_of("stop", "run"), RUN_VERB_STOP);
    CHECK_EQ_U64(test, verb_of("publish", "run"), RUN_VERB_PUBLISH);
    CHECK_EQ_U64(test, verb_of("discard", "run"), RUN_VERB_DISCARD);
    CHECK_EQ_U64(test, verb_of("retry", "run"), RUN_VERB_RETRY);
    CHECK_EQ_U64(test, verb_of("issues", "run"), RUN_VERB_ISSUES);
}

static void t_other_lines_are_ignored(ctest_t *test) {
    run_asked asked;
    run_start_asked start;
    CHECK_EQ_U64(test, verb_of("add", "run"), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, verb_of("Start", "run"), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, verb_of("start", "skeleton"), SCREEN_RUN_NONE);
    CHECK_EQ_U64(test, verb_of("start", "runs"), SCREEN_RUN_NONE);
    CHECK(test, !screen_run_read(&room, core_str_from_cstr("not json"), &asked));
    CHECK(test, !screen_run_read_start(&room, core_str_from_cstr("not json"), &start));
    CHECK(test, !screen_run_read_start(&room, action("retry", "run", "{\"issue\":\"576\"}"), &start));
    CHECK(test, !screen_run_read(&room, action("start", "run", "{\"issue\":\"576\"}"), &asked));
    CHECK_EQ_U64(test, screen_run_verb(NULL), SCREEN_RUN_NONE);
}

static void t_the_issue_is_text_or_a_number(ctest_t *test) {
    CHECK_EQ_U64(test, issue_of("{\"issue\":\"576\"}"), ISSUE);
    CHECK_EQ_U64(test, issue_of("{\"issue\":576}"), ISSUE);
    CHECK_EQ_U64(test, issue_of("{\"issue\":\"  576 \"}"), ISSUE);
    CHECK_EQ_U64(test, issue_of("{\"other\":{\"issue\":1},\"issue\":\"576\"}"), ISSUE);
    CHECK_EQ_U64(test, issue_of("{\"issue\":\"99999999\"}"), MOST);
}

static void t_a_bad_issue_goes_out_as_none(ctest_t *test) {
    static const char *const bad[] = {
        "{}", "{\"issue\":\"\"}", "{\"issue\":\"12a\"}", "{\"issue\":\"123456789\"}", "{\"issue\":-5}", "{\"issue\":1.5}",
        "{\"issue\":1e3}", "{\"issue\":null}", "{\"issue\":true}", "{\"issue\":[576]}", "{\"issue\":{\"issue\":576}}",
        "{\"issue\":\"5 7\"}", "{\"other\":576}", "{\"other\":{\"issue\":576}}",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_U64(test, issue_of(bad[index]), 0u);
}

static void t_only_a_start_carries_an_issue(ctest_t *test) {
    run_asked asked;
    run_asked want;
    run_start_asked start;
    run_start_asked want_start = {.issue = ISSUE, .source = RUN_SOURCE_SCREEN};
    CHECK(test, screen_run_read_start(&room, action("start", "run", "{\"issue\":\"576\",\"run\":\"715\"}"), &start));
    CHECK_EQ_MEM(test, &start, sizeof start, &want_start, sizeof want_start);
    CHECK(test, screen_run_read(&room, action("retry", "run", "{\"issue\":\"576\",\"run\":\"715\"}"), &asked));
    want = (run_asked){.run_id = 715, .verb = RUN_VERB_RETRY, .source = RUN_SOURCE_SCREEN};
    CHECK_EQ_MEM(test, &asked, sizeof asked, &want, sizeof want);
    CHECK(test, screen_run_read(&room, action("issues", "run", "{\"run\":\"715\"}"), &asked));
    CHECK_EQ_U64(test, asked.run_id, 0u);
}

static bool limited(const char *context, uint32_t wall_limit_ms, uint16_t steps, uint8_t given) {
    run_start_asked asked;
    run_start_asked want = {.wall_limit_ms = wall_limit_ms, .steps = steps, .given = given, .source = RUN_SOURCE_SCREEN};
    if (!screen_run_read_start(&room, action("start", "run", context), &asked)) return false;
    return memcmp(&asked, &want, sizeof want) == 0;
}

static void t_an_empty_limit_is_not_given(ctest_t *test) {
    CHECK(test, limited("{}", 0u, 0u, 0u));
    CHECK(test, limited("{\"minutes\":\"\",\"steps\":\"  \"}", 0u, 0u, 0u));
    CHECK(test, limited("{\"minutes\":\"45\"}", 45u * RUN_MINUTE_MS, 0u, RUN_GIVEN_WALL));
    CHECK(test, limited("{\"steps\":\" 200 \"}", 0u, 200u, RUN_GIVEN_STEPS));
    CHECK(test, limited("{\"minutes\":60,\"steps\":500}", RUN_ASKED_WALL_MAX_MS, RUN_STEPS_MAX, RUN_GIVEN_ALL));
    CHECK(test, limited("{\"other\":{\"steps\":7}}", 0u, 0u, 0u));
}

static void t_a_wrong_limit_is_given_and_never_a_default(ctest_t *test) {
    static const char *const bad[] = {"\"0\"", "\"abc\"", "\"-5\"", "\"1.5\"", "\"12a\"", "\"99999\"", "null", "true", "[7]", "{\"steps\":7}"};
    char context[64];
    core_buf_t text;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        (void)core_buf_init(&text, context, sizeof context);
        core_buf_put_str(&text, core_str_from_cstr("{\"steps\":"));
        core_buf_put_str(&text, core_str_from_cstr(bad[index]));
        core_buf_put_str(&text, core_str_from_cstr("}"));
        CHECK(test, limited(core_buf_cstr(&text), 0u, 0u, RUN_GIVEN_STEPS));
    }
    CHECK(test, limited("{\"minutes\":\"abc\"}", 0u, 0u, RUN_GIVEN_WALL));
    CHECK(test, limited("{\"minutes\":\"9999\",\"steps\":\"900\"}", 9999u * RUN_MINUTE_MS, 900u, RUN_GIVEN_ALL));
}

static uint64_t run_of(const char *name, const char *context) {
    run_asked asked;
    return screen_run_read(&room, action(name, "run", context), &asked) ? asked.run_id : UINT64_MAX;
}

static void t_a_press_carries_the_run_it_was_drawn_for(ctest_t *test) {
    CHECK_EQ_U64(test, run_of("stop", "{\"run\":\"715\"}"), 715u);
    CHECK_EQ_U64(test, run_of("publish", "{\"run\":715}"), 715u);
    CHECK_EQ_U64(test, run_of("discard", "{\"run\":\"9223372036854775807\"}"), INT64_MAX);
    CHECK_EQ_U64(test, run_of("retry", "{}"), 0u);
    CHECK_EQ_U64(test, run_of("retry", "{\"run\":\"\"}"), 0u);
    CHECK_EQ_U64(test, run_of("retry", "{\"run\":\"71x\"}"), 0u);
    CHECK_EQ_U64(test, run_of("retry", "{\"run\":\"18446744073709551617\"}"), 0u);
    CHECK_EQ_U64(test, run_of("retry", "{\"issue\":\"576\"}"), 0u);
}

static bool shows(const char *name, const char *surface, const char *context, const run_show_asked *want) {
    run_show_asked asked;
    if (!screen_run_read_show(&room, action(name, surface, context), &asked)) return false;
    return memcmp(&asked, want, sizeof asked) == 0;
}

static void t_a_press_opens_the_disk_page(ctest_t *test) {
    run_show_asked want = {.what = RUN_SHOW_DISK};
    CHECK(test, shows("disks", "run", "{}", &want) && shows("disks", "run", "{\"run\":715,\"part\":2}", &want));
    CHECK(test, !shows("disks", "runs", "{}", &want));
}

static void t_a_press_opens_a_part_of_the_patch(ctest_t *test) {
    run_show_asked want = {.run_id = 715, .part = 2, .what = RUN_SHOW_PATCH};
    CHECK(test, shows("patch", "run", "{\"run\":\"715\",\"part\":\"2\"}", &want));
    want.part = 0;
    CHECK(test, shows("patch", "run", "{\"run\":\"715\"}", &want) && shows("patch", "run", "{\"run\":715,\"part\":\"x\"}", &want));
    want.run_id = 0;
    CHECK(test, shows("patch", "run", "{}", &want));
    want = (run_show_asked){.run_id = 715, .part = 1, .what = RUN_SHOW_SAID};
    CHECK(test, shows("patch", "run", "{\"run\":\"715\",\"part\":\"1\",\"what\":\"3\"}", &want));
    want = (run_show_asked){.run_id = 715, .what = RUN_SHOW_PATCH};
    CHECK(test, shows("patch", "run", "{\"run\":715,\"what\":4}", &want));
}

static void t_a_press_opens_a_log_or_closes_the_page(ctest_t *test) {
    run_show_asked want = {.what = RUN_SHOW_LOG};
    CHECK(test, shows("log", "run", "{}", &want));
    CHECK(test, shows("log", "run", "{\"run\":\"71x\"}", &want));
    want.run_id = 715;
    CHECK(test, shows("log", "run", "{\"run\":\"715\"}", &want) && shows("log", "run", "{\"run\":715,\"part\":2,\"what\":3}", &want));
    CHECK(test, !shows("log", "runs", "{}", &want) && !shows("retry", "run", "{}", &want));
    CHECK_EQ_U64(test, verb_of("patch", "run"), SCREEN_RUN_NONE);
}

static void t_a_press_on_an_entry_opens_its_run(ctest_t *test) {
    run_show_asked want = {.run_id = 715, .what = RUN_SHOW_PATCH};
    CHECK(test, shows("foryou.open", "run", "{\"row\":\"715\"}", &want) && shows("news.open", "run", "{\"row\":\"715\"}", &want));
    want.what = RUN_SHOW_LOG;
    CHECK(test, shows("agents.open", "run", "{\"row\":\"715\"}", &want));
    CHECK(test, !shows("foryou.open", "runs", "{\"row\":\"715\"}", &want) && !shows("agents.open", "run", "{\"row\":\"71x\"}", &want));
    want = (run_show_asked){.what = RUN_SHOW_LOG};
    CHECK(test, !shows("agents.open", "run", "{}", &want) && !shows("agents.open", "run", "{\"run\":\"715\"}", &want));
    CHECK(test, !shows("agents.opens", "run", "{\"row\":\"715\"}", &want) && !shows("agents", "run", "{\"row\":\"715\"}", &want));
}

static void t_a_press_opens_the_note(ctest_t *test) {
    run_show_asked want = {.run_id = 715, .what = RUN_SHOW_NOTE};
    CHECK(test, shows("patch", "run", "{\"run\":\"715\",\"what\":5}", &want));
}

static void t_the_module_emits_the_ask(ctest_t *test) {
    const ev_handler *handler = &screen_run_module.handlers[0];
    CHECK_EQ_STR(test, screen_run_module.name, "screen.run");
    CHECK_EQ_U64(test, screen_run_module.handler_count, 1u);
    CHECK_EQ_U64(test, handler->kind, SCREEN_UI_ACTION);
    CHECK_EQ_U64(test, handler->emit_count, 4u);
    CHECK_EQ_U64(test, handler->emits[3].kind, RUN_AGAIN_ASKED);
    CHECK(test, handler->emits[3].entry == &run_again_asked_entry);
    CHECK_EQ_U64(test, handler->emits[2].kind, RUN_START_ASKED);
    CHECK(test, handler->emits[2].entry == &run_start_asked_entry);
    CHECK_EQ_U64(test, handler->emits[1].kind, RUN_SHOW_ASKED);
    CHECK(test, handler->emits[1].entry == &run_show_asked_entry);
    CHECK_EQ_U64(test, handler->emits[0].kind, RUN_ASKED);
    CHECK(test, handler->emits[0].entry == &run_asked_entry);
    CHECK_EQ_U64(test, screen_run_module.scratch_bytes, sizeof(screen_run_scratch));
    CHECK_EQ_U64(test, screen_run_module.state_bytes, 0u);
}

CTEST_SUITE("screen_run",
            {"a_press_opens_the_note", t_a_press_opens_the_note},
            {"a_press_on_an_entry_opens_its_run", t_a_press_on_an_entry_opens_its_run},
            {"every_action_has_its_verb", t_every_action_has_its_verb},
            {"other_lines_are_ignored", t_other_lines_are_ignored},
            {"the_issue_is_text_or_a_number", t_the_issue_is_text_or_a_number},
            {"a_bad_issue_goes_out_as_none", t_a_bad_issue_goes_out_as_none},
            {"only_a_start_carries_an_issue", t_only_a_start_carries_an_issue},
            {"an_empty_limit_is_not_given", t_an_empty_limit_is_not_given},
            {"a_wrong_limit_is_given_and_never_a_default", t_a_wrong_limit_is_given_and_never_a_default},
            {"a_press_carries_the_run_it_was_drawn_for", t_a_press_carries_the_run_it_was_drawn_for},
            {"a_press_opens_the_disk_page", t_a_press_opens_the_disk_page},
            {"a_press_opens_a_part_of_the_patch", t_a_press_opens_a_part_of_the_patch},
            {"a_press_opens_a_log_or_closes_the_page", t_a_press_opens_a_log_or_closes_the_page},
            {"the_module_emits_the_ask", t_the_module_emits_the_ask})
