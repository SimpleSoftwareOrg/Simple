#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/alivebeat/alivebeat.h"

enum { BEGIN_MS = 1000000, ATTEMPTS = 16, LONG_PLACE = 108, KEPT_BYTES = 128 };

typedef struct kept_text {
    size_t length;
    char letters[KEPT_BYTES];
} kept_text;

typedef struct attempt {
    kept_text place;
    kept_text words;
} attempt;

typedef struct time_case {
    const char *watchdog_us;
    uint64_t every_ms;
} time_case;

static alivebeat beat;
static attempt attempts[ATTEMPTS];
static uint32_t tried;
static uint32_t refused;

static bool keep(kept_text *kept, core_str_t text) {
    if (text.len > sizeof kept->letters) return false;
    kept->length = text.len;
    if (text.len > 0u) memcpy(kept->letters, text.ptr, text.len);
    return true;
}

static bool is_kept(const kept_text *kept, core_str_t text) {
    return core_str_eq((core_str_t){kept->letters, kept->length}, text);
}

static bool take(void *context, core_str_t place, core_str_t words) {
    bool taken = false;
    (void)context;
    if (tried >= ATTEMPTS || !keep(&attempts[tried].place, place) || !keep(&attempts[tried].words, words)) return false;
    tried++;
    taken = (refused >> tried & 1u) == 0;
    return taken;
}

static void begin(core_str_t place, const char *watchdog_us) {
    const alivebeat_settings settings = {place, core_str_from_cstr(watchdog_us), {NULL, take}};
    tried = 0;
    refused = 0;
    alivebeat_init(&beat, &settings);
}

static void begin_usual(const char *watchdog_us) {
    begin(core_str_from_cstr("/run/notify"), watchdog_us);
}

static bool one_more(uint32_t before, const char *words) {
    return tried == before + 1u && is_kept(&attempts[before].words, core_str_from_cstr(words)) &&
           is_kept(&attempts[before].place, beat.place);
}

static bool sends(uint64_t now_ms, const char *words) {
    uint32_t before = tried;
    alivebeat_send(&beat, now_ms);
    return one_more(before, words);
}

static bool silent(uint64_t now_ms) {
    uint32_t before = tried;
    alivebeat_send(&beat, now_ms);
    return tried == before;
}

static bool stops(void) {
    uint32_t before = tried;
    bool sent = alivebeat_stopping(&beat);
    return sent && one_more(before, "STOPPING=1");
}

static bool runs(const char *watchdog_us) {
    begin_usual(watchdog_us);
    alivebeat_ready(&beat);
    return sends(BEGIN_MS, "READY=1");
}

static void t_half_of_the_asked_time(ctest_t *test) {
    static const time_case rows[] = {{"0", 0},
                                     {"1", 1},
                                     {"1999", 1},
                                     {"3999", 1},
                                     {"4000", 2},
                                     {"1000000", 500},
                                     {"30000000", 15000},
                                     {"0030000000", 15000},
                                     {"18446744073709551615", 9223372036854775},
                                     {"18446744073709551616", 0},
                                     {"", 0},
                                     {NULL, 0},
                                     {"30s", 0},
                                     {" 30000000", 0},
                                     {"-1", 0},
                                     {"+1", 0},
                                     {"1.5", 0}};
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        CHECK_EQ_U64(test, alivebeat_every_ms(core_str_from_cstr(rows[row].watchdog_us)), rows[row].every_ms);
    }
}

static void t_a_beat_each_half(ctest_t *test) {
    CHECK(test, runs("30000000"));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 14999));
    CHECK(test, sends(BEGIN_MS + 15000, "WATCHDOG=1"));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 29999));
    CHECK(test, sends(BEGIN_MS + 30000, "WATCHDOG=1"));
    CHECK(test, runs("1000000"));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 499));
    CHECK(test, sends(BEGIN_MS + 500, "WATCHDOG=1"));
}

static void t_no_beat_without_a_turn(ctest_t *test) {
    CHECK(test, runs("30000000"));
    CHECK(test, silent(BEGIN_MS + 15000));
    CHECK(test, silent(BEGIN_MS + 60000));
    alivebeat_turn_done(&beat);
    CHECK(test, sends(BEGIN_MS + 60000, "WATCHDOG=1"));
    CHECK(test, silent(BEGIN_MS + 80000));
    begin_usual("30000000");
    alivebeat_ready(&beat);
    alivebeat_turn_done(&beat);
    CHECK(test, sends(BEGIN_MS, "READY=1"));
    CHECK(test, silent(BEGIN_MS + 15000));
}

static void t_no_beat_when_an_append_failed(ctest_t *test) {
    CHECK(test, runs("30000000"));
    alivebeat_turn_done(&beat);
    alivebeat_appended(&beat, false);
    CHECK(test, silent(BEGIN_MS + 15000));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 30000));
    alivebeat_turn_done(&beat);
    alivebeat_appended(&beat, true);
    CHECK(test, sends(BEGIN_MS + 30001, "WATCHDOG=1"));
}

static void t_an_append_that_failed_before_ready_counts(ctest_t *test) {
    begin_usual("30000000");
    alivebeat_appended(&beat, false);
    alivebeat_ready(&beat);
    CHECK(test, sends(BEGIN_MS, "READY=1"));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 15000));
}

static void use_all(void) {
    alivebeat_ready(&beat);
    alivebeat_send(&beat, BEGIN_MS);
    alivebeat_turn_done(&beat);
    alivebeat_appended(&beat, true);
    alivebeat_send(&beat, BEGIN_MS + 15000);
    if (alivebeat_stopping(&beat)) tried++;
}

static void t_without_the_names_nothing_is_sent(ctest_t *test) {
    static const char *const places[] = {NULL, "", "/", "@", "run/notify", "vsock:2:1"};
    static const char *const times[] = {NULL, "0", "30s"};
    char letters[LONG_PLACE];
    memset(letters, 'a', sizeof letters);
    letters[0] = '/';
    for (size_t row = 0; row < sizeof places / sizeof places[0]; row++) {
        begin(core_str_from_cstr(places[row]), "30000000");
        use_all();
        CHECK_EQ_U64(test, tried, 0);
    }
    begin((core_str_t){letters, 108}, "30000000");
    use_all();
    CHECK_EQ_U64(test, tried, 0);
    begin((core_str_t){letters, 107}, "30000000");
    alivebeat_ready(&beat);
    CHECK(test, sends(BEGIN_MS, "READY=1"));
    for (size_t row = 0; row < sizeof times / sizeof times[0]; row++) {
        CHECK(test, runs(times[row]));
        alivebeat_turn_done(&beat);
        CHECK(test, silent(BEGIN_MS + 90000));
        CHECK(test, stops());
    }
}

static void t_ready_is_said_once(ctest_t *test) {
    begin_usual("30000000");
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS));
    alivebeat_ready(&beat);
    CHECK(test, sends(BEGIN_MS + 1, "READY=1"));
    alivebeat_ready(&beat);
    CHECK(test, silent(BEGIN_MS + 2));
    CHECK(test, silent(BEGIN_MS + 3));
}

static void t_stopping_is_said_once_and_last(ctest_t *test) {
    CHECK(test, runs("30000000"));
    CHECK(test, stops());
    CHECK(test, !alivebeat_stopping(&beat));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 90000));
    alivebeat_ready(&beat);
    CHECK(test, silent(BEGIN_MS + 90001));
    CHECK_EQ_U64(test, tried, 2);
    begin_usual("30000000");
    CHECK(test, stops());
    alivebeat_ready(&beat);
    CHECK(test, silent(BEGIN_MS));
    begin_usual("30000000");
    refused = 1u << 1;
    CHECK(test, !stops());
    CHECK(test, !alivebeat_stopping(&beat));
    CHECK_EQ_U64(test, tried, 1);
}

static void t_what_was_not_taken_is_said_again(ctest_t *test) {
    begin_usual("30000000");
    refused = 1u << 1 | 1u << 3;
    alivebeat_ready(&beat);
    CHECK(test, sends(BEGIN_MS, "READY=1"));
    CHECK(test, sends(BEGIN_MS + 1, "READY=1"));
    alivebeat_turn_done(&beat);
    CHECK(test, sends(BEGIN_MS + 15001, "WATCHDOG=1"));
    CHECK(test, sends(BEGIN_MS + 15002, "WATCHDOG=1"));
    CHECK(test, silent(BEGIN_MS + 15003));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS + 30001));
    CHECK(test, sends(BEGIN_MS + 30002, "WATCHDOG=1"));
}

static void t_a_clock_that_goes_back(ctest_t *test) {
    CHECK(test, runs("30000000"));
    alivebeat_turn_done(&beat);
    CHECK(test, silent(BEGIN_MS - 1));
    CHECK(test, silent(0));
    CHECK(test, sends(BEGIN_MS + 15000, "WATCHDOG=1"));
}

static void t_no_port_no_words(ctest_t *test) {
    const alivebeat_settings settings = {core_str_from_cstr("/run/notify"), core_str_from_cstr("30000000"), {NULL, NULL}};
    tried = 0;
    alivebeat_init(&beat, &settings);
    use_all();
    CHECK_EQ_U64(test, tried, 0);
    CHECK(test, beat.state == ALIVEBEAT_OFF);
}

CTEST_SUITE("alivebeat",
            {"half_of_the_asked_time", t_half_of_the_asked_time},
            {"a_beat_each_half", t_a_beat_each_half},
            {"no_beat_without_a_turn", t_no_beat_without_a_turn},
            {"no_beat_when_an_append_failed", t_no_beat_when_an_append_failed},
            {"an_append_that_failed_before_ready_counts", t_an_append_that_failed_before_ready_counts},
            {"without_the_names_nothing_is_sent", t_without_the_names_nothing_is_sent},
            {"ready_is_said_once", t_ready_is_said_once},
            {"stopping_is_said_once_and_last", t_stopping_is_said_once_and_last},
            {"what_was_not_taken_is_said_again", t_what_was_not_taken_is_said_again},
            {"a_clock_that_goes_back", t_a_clock_that_goes_back},
            {"no_port_no_words", t_no_port_no_words})
