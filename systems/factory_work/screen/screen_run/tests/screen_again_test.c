#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_run/screen_run.h"
#include "systems/factory_work/screen/screen_run/src/screen_run_glue.h"

enum { LINE_BYTES = 8192, RUN = 715, HASH_BYTE = 0xA7, LETTERS_MOST = 500, SENT_BYTES = RUN_AGAIN_ASKED_BYTES + RUN_NOTE_MAX };

static const char HASH[] = "a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7";

static screen_run_scratch room;
static char line[LINE_BYTES];
static char note_room[LINE_BYTES];
static core_buf_t text;
static unsigned char sent[SENT_BYTES];
static uint32_t sent_bytes;
static uint32_t sent_count;
static uint16_t sent_kind;

static void put(const char *part) {
    core_buf_put_str(&text, core_str_from_cstr(part));
}

static core_str_t press(const char *surface, const char *run, const char *hash, const char *note) {
    (void)core_buf_init(&text, line, sizeof line);
    put("{\"version\":\"1.0\",\"action\":{\"name\":\"again\",\"surfaceId\":\"");
    put(surface);
    put("\",\"sourceComponentId\":\"patch_go\",\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{\"run\":");
    put(run);
    put(",\"patch\":");
    put(hash);
    put(",\"note\":");
    put(note);
    put("}}}");
    return core_buf_str(&text);
}

static core_str_t good(const char *note) {
    char quoted[sizeof HASH + 2u];
    core_buf_t hash;
    (void)core_buf_init(&hash, quoted, sizeof quoted);
    core_buf_put_char(&hash, '"');
    core_buf_put_str(&hash, core_str_from_cstr(HASH));
    core_buf_put_char(&hash, '"');
    return press("run", "\"715\"", core_buf_cstr(&hash), note);
}

static unsigned char *keep_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    sent_count++;
    sent_kind = kind;
    sent_bytes = len;
    return len <= sizeof sent ? sent : NULL;
}

static void keep_commit(ev_out *out) {
    (void)out;
}

static void *give_room(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof room;
    return &room;
}

static const ev_out_ops keep_out_ops = {.reserve = keep_reserve, .commit = keep_commit, .scratch = give_room};

static uint32_t press_sends(core_str_t action) {
    ui_action event = {.bytes = action.len & UINT32_MAX};
    ev_view view = {.tail = (const unsigned char *)action.ptr, .tail_bytes = event.bytes};
    ev_head head = {.seq = 1u};
    ev_out out = {.ops = &keep_out_ops};
    sent_count = 0;
    screen_run_on_action(&view, &head, &event, &out);
    return sent_count;
}

static bool carries(const char *note, size_t bytes) {
    run_again_asked got;
    run_again_asked want = {.run_id = RUN, .note_bytes = bytes & UINT16_MAX, .source = RUN_SOURCE_SCREEN};
    memset(want.patch, HASH_BYTE, sizeof want.patch);
    if (sent_count != 1u || sent_kind != RUN_AGAIN_ASKED || sent_bytes != sizeof got + bytes) return false;
    memcpy(&got, sent, sizeof got);
    return memcmp(&got, &want, sizeof got) == 0 && memcmp(sent + sizeof got, note, bytes) == 0;
}

static void t_a_press_asks_for_another_try_with_the_note(ctest_t *test) {
    CHECK_EQ_U64(test, press_sends(good("\"MARKED \\\"a\\\"\\nb\"")), 1u);
    CHECK(test, carries("MARKED \"a\"\nb", sizeof "MARKED \"a\"\nb" - 1u));
    CHECK_EQ_U64(test, press_sends(press("run", "715", "\"a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7\"", "\"x\"")), 1u);
    CHECK(test, carries("x", 1u));
}

static bool the_longest(const char *letter) {
    core_buf_t note;
    (void)core_buf_init(&note, note_room, sizeof note_room);
    core_buf_put_char(&note, '"');
    for (uint32_t index = 0; index < LETTERS_MOST; index++) core_buf_put_str(&note, core_str_from_cstr(letter));
    core_buf_put_char(&note, '"');
    if (press_sends(good(core_buf_cstr(&note))) != 1u) return false;
    return carries(note_room + 1, core_buf_str(&note).len - 2u);
}

static void t_the_longest_note_goes_out_whole(ctest_t *test) {
    CHECK(test, the_longest("w") && the_longest("\xD0\xB6") && the_longest("\xE2\x82\xAC") && the_longest("\xF0\x9F\x8E\xB5"));
}

static void t_without_a_note_nothing_goes_out(ctest_t *test) {
    static const char *const bad[] = {"\"\"", "\"  \\n\\t \"", "null", "5", "{}", "[\"x\"]"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_U64(test, press_sends(good(bad[index])), 0u);
}

static void t_a_note_of_invisible_letters_is_left_to_run_order(ctest_t *test) {
    CHECK_EQ_U64(test, press_sends(good("\"\\u200b\"")), 1u);
    CHECK(test, carries("\xE2\x80\x8B", 3u));
}

static void t_without_a_whole_hash_nothing_goes_out(ctest_t *test) {
    static const char *const bad[] = {
        "\"\"", "\"a7\"", "null", "7", "\"a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a\"",
        "\"a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7\"", "\"g7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7\"",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, press_sends(press("run", "\"715\"", bad[index], "\"x\"")), 0u);
    }
}

static void t_without_a_run_nothing_goes_out(ctest_t *test) {
    static const char hash[] = "\"a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7a7\"";
    static const char *const bad[] = {"\"\"", "0", "\"71x\"", "null", "-5", "\"18446744073709551617\""};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, press_sends(press("run", bad[index], hash, "\"x\"")), 0u);
    }
    CHECK_EQ_U64(test, press_sends(press("runs", "\"715\"", hash, "\"x\"")), 0u);
}

CTEST_SUITE("screen_again",
            {"a_press_asks_for_another_try_with_the_note", t_a_press_asks_for_another_try_with_the_note},
            {"the_longest_note_goes_out_whole", t_the_longest_note_goes_out_whole},
            {"without_a_note_nothing_goes_out", t_without_a_note_nothing_goes_out},
            {"a_note_of_invisible_letters_is_left_to_run_order", t_a_note_of_invisible_letters_is_left_to_run_order},
            {"without_a_whole_hash_nothing_goes_out", t_without_a_whole_hash_nothing_goes_out},
            {"without_a_run_nothing_goes_out", t_without_a_run_nothing_goes_out})
