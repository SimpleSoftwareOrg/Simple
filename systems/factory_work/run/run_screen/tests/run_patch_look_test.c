#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536, FILES = 3, ADDED = 120, REMOVED = 4, OLDER_RUN = 990 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static core_buf_t out;

static bool emits(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    (void)a2ui_view_init(&surface, &caps, &mem);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    if (run_screen_render(&request) != A2UI_VIEW_OK) return false;
    return a2ui_view_emit_full(&surface, &scratch, &out) == A2UI_VIEW_OK;
}

static bool has(const char *part) {
    return strstr(core_buf_cstr(&out), part) != NULL;
}

static bool shows(const char *part) {
    return emits() && has(part);
}

static run_ledger_row *open_ready(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->files = FILES;
    row->added = ADDED;
    row->removed = REMOVED;
    return row;
}

static void t_the_page_names_the_run_the_hash_and_the_part(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(1, 3);
    CHECK(test, emits());
    CHECK(test, has("\"children\":[\"run_title\",\"patch_card\"]"));
    CHECK(test, has("\"children\":[\"patch_title\",\"patch_facts\",\"patch_buttons\",\"run_log_area\"]"));
    CHECK(test, has("\"children\":[\"patch_publish\",\"patch_back\",\"patch_next\",\"patch_close\"]"));
    CHECK(test, has("\"maxLines\":0,\"followTail\":false"));
    CHECK(test, has("\"patch\":{\"run\":\"1000\",\"title\":\"Patch of run 1000, issue #576: Ready\","
                    "\"facts\":\"Patch 1a1a1a1a, 4096 bytes, 3 files, +120 -4. Part 2 of 3.\",\"note\":\"\","
                    "\"back\":\"0\",\"next\":\"2\",\"publish\":true,\"earlier\":true,\"later\":true}"));
}

static void t_the_card_names_the_same_hash(ctest_t *test) {
    (void)open_ready();
    look_kit_patch(0, 1)->open = 0;
    CHECK(test, shows("\"result\":\"3 files, +120 -4, patch 1a1a1a1a check passed, without a report\""));
    CHECK(test, has("\"path\":\"/can/patch\",\"value\":true") && has("\"patch\":{}"));
    CHECK(test, has("\"maxLines\":40,\"followTail\":true") && !has("[\"run_title\",\"patch_card\"]"));
}

static void t_a_run_without_a_stored_patch_has_none_to_show(ctest_t *test) {
    run_ledger_row *row = open_ready();
    look_kit_patch(0, 1)->open = 0;
    memset(row->patch, 0, sizeof row->patch);
    CHECK(test, shows("\"path\":\"/can/patch\",\"value\":false"));
    CHECK(test, !has("1a1a1a1a"));
}

static void t_hidden_places_are_said_above_the_part(ctest_t *test) {
    (void)open_ready();
    look_kit_patch(0, 2)->hidden = 2;
    CHECK(test, shows("[\"patch_title\",\"patch_facts\",\"patch_note\",\"patch_buttons\",\"run_log_area\"]"));
    CHECK(test, has("\"note\":\"2 places in this part are hidden by stars: they look like keys or paths of this machine.\""));
    look_kit_patch(0, 2)->hidden = 1;
    CHECK(test, shows("\"note\":\"1 place in this part is hidden by stars: it looks like a key or a path of this machine.\""));
}

static void t_a_lost_patch_shows_no_text_and_no_publish(ctest_t *test) {
    (void)open_ready();
    look_kit_patch(0, 0)->status = RUN_SHOW_LOST;
    CHECK(test, shows("[\"patch_title\",\"patch_facts\",\"patch_note\",\"patch_buttons\",\"run_log_area\"]"));
    CHECK(test, has("\"children\":[\"patch_publish\",\"patch_close\"]"));
    CHECK(test, has("\"note\":\"The stored patch is missing or does not match this hash, so its text is not shown and Publish is off.\""));
    CHECK(test, has("\"publish\":false,\"earlier\":false,\"later\":false}"));
    CHECK(test, has("Patch 1a1a1a1a, 4096 bytes, 3 files, +120 -4\""));
}

static void t_publish_belongs_to_this_run_and_this_hash(ctest_t *test) {
    run_ledger_row *row = open_ready();
    run_screen_patch *patch = look_kit_patch(0, 1);
    CHECK(test, shows("\"publish\":true,\"earlier\":false"));
    patch->hash[sizeof patch->hash - 1u]++;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
    patch = look_kit_patch(0, 1);
    patch->bytes++;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
    patch = look_kit_patch(0, 1);
    patch->run_id = OLDER_RUN;
    CHECK(test, shows("\"publish\":false,\"earlier\":false") && has("\"title\":\"Patch of run 990\""));
    (void)look_kit_patch(0, 1);
    row->phase = RUN_PHASE_PUBLISHING;
    CHECK(test, shows("\"publish\":false,\"earlier\":false"));
}

static void t_an_earlier_run_is_published_from_its_own_page(ctest_t *test) {
    run_ledger_row *row = open_ready();
    (void)look_kit_patch(0, 1);
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    look_kit_view.patch.run_id = OLDER_RUN;
    row[1].phase = RUN_PHASE_RUNNING;
    look_kit_ledger.used = 2;
    CHECK(test, shows("\"patch\":{\"run\":\"990\",\"title\":\"Patch of run 990, issue #576: Ready\""));
    CHECK(test, has("\"publish\":true,\"earlier\":false") && has("\"run\":\"1000\""));
    CHECK(test, has("\"publish\",\"context\":{\"run\":{\"@path\":\"/patch/run\"}}"));
}

static void t_the_ends_have_no_further_part(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(0, 2);
    CHECK(test, shows("\"earlier\":false,\"later\":true}"));
    (void)look_kit_patch(1, 2);
    CHECK(test, shows("\"earlier\":true,\"later\":false}"));
    (void)look_kit_patch(0, 1);
    CHECK(test, shows("\"children\":[\"patch_publish\",\"patch_close\"]"));
}

static void t_an_answer_shows_on_the_page(ctest_t *test) {
    (void)open_ready();
    (void)look_kit_patch(0, 1);
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    CHECK(test, shows("[\"patch_title\",\"patch_facts\",\"run_answer\",\"patch_buttons\",\"run_log_area\"]"));
}

CTEST_SUITE("run_patch_look",
            {"the_page_names_the_run_the_hash_and_the_part", t_the_page_names_the_run_the_hash_and_the_part},
            {"the_card_names_the_same_hash", t_the_card_names_the_same_hash},
            {"a_run_without_a_stored_patch_has_none_to_show", t_a_run_without_a_stored_patch_has_none_to_show},
            {"hidden_places_are_said_above_the_part", t_hidden_places_are_said_above_the_part},
            {"a_lost_patch_shows_no_text_and_no_publish", t_a_lost_patch_shows_no_text_and_no_publish},
            {"publish_belongs_to_this_run_and_this_hash", t_publish_belongs_to_this_run_and_this_hash},
            {"an_earlier_run_is_published_from_its_own_page", t_an_earlier_run_is_published_from_its_own_page},
            {"the_ends_have_no_further_part", t_the_ends_have_no_further_part},
            {"an_answer_shows_on_the_page", t_an_answer_shows_on_the_page})
