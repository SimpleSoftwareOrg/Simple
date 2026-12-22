#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/keybook.h"
#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { SILENCE_RUN = 8, SILENCE_ARGS = 256 };

static const char SILENCE_MARK[] = "7046831952:MarkedValueThatMustNeverBeSeenAbc";

static chan_keys_bench silence_bench;
static keybook silence_book;

static bool chan_keys_silence_broken(const void *area, size_t area_bytes) {
    char run[SILENCE_RUN + 1] = {0};
    for (size_t place = 0u; place + SILENCE_RUN < sizeof SILENCE_MARK; place++) {
        memcpy(run, SILENCE_MARK + place, SILENCE_RUN);
        if (chan_keys_bench_holds(area, area_bytes, run)) return true;
    }
    return false;
}

static bool chan_keys_silence_outputs_broken(void) {
    for (uint32_t index = 0u; index < evtest_output_count(&silence_bench.kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&silence_bench.kit.bench, index, &head, &payload)) return true;
        if (chan_keys_silence_broken(payload, head.len)) return true;
    }
    return chan_keys_silence_broken(silence_bench.reply, sizeof silence_bench.reply);
}

static channels_key_changed chan_keys_silence_event(ctest_t *test, uint8_t action) {
    keybook_fact fact;
    channels_key_changed event = {.key = 1u, .action = action, .person = 1u};
    CHECK_EQ_I64(test, keybook_facts(&silence_book, core_str_from_cstr(posting_keys_rules[0].name), &fact), KEYBOOK_OK);
    event.at_utc = (int64_t)fact.seconds;
    event.change = (uint32_t)fact.change;
    event.is_set = fact.set ? 1u : 0u;
    event.has_previous = fact.has_previous ? 1u : 0u;
    memcpy(event.fingerprint, fact.fingerprint, sizeof event.fingerprint);
    return event;
}

static void chan_keys_silence_step(ctest_t *test, uint8_t action) {
    channels_key_changed event = chan_keys_silence_event(test, action);
    CHECK(test, !chan_keys_silence_broken(&event, sizeof event));
    CHECK_EQ_I64(test, chan_keys_bench_push(&silence_bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&silence_bench, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, silence_bench.is_error, 0);
    CHECK(test, !chan_keys_silence_outputs_broken());
    CHECK(test, !chan_keys_silence_broken(chan_keys_bench_state(), sizeof(chan_keys_state)));
    CHECK(test, !chan_keys_silence_broken(silence_bench.kit.extra.journal, silence_bench.kit.journal_used));
}

static void t_chan_keys_silence_a_marked_value_is_in_no_record_answer_or_state(ctest_t *test) {
    static const uint8_t salt[KEYBOOK_SALT_BYTES] = {9u, 8u, 7u};
    keybook_by who = {.person = 1u, .seconds = 1800000060u, .source = KEYBOOK_SOURCE_PERSON};
    core_str_t name = core_str_from_cstr(posting_keys_rules[0].name);
    CHECK(test, chan_keys_bench_open(&silence_bench));
    chan_keys_bench_seed_people();
    CHECK(test, keybook_form_ok(&posting_keys_rules[0], core_str_from_cstr(SILENCE_MARK)));
    CHECK_EQ_I64(test, keybook_new(&silence_book, salt), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_set(&silence_book, name, core_str_from_cstr(SILENCE_MARK), &who), KEYBOOK_OK);
    CHECK(test, chan_keys_silence_broken(&silence_book, sizeof silence_book));
    chan_keys_silence_step(test, CHANNELS_KEY_SET);
    CHECK_EQ_I64(test, keybook_set(&silence_book, name, core_str_from_cstr("80:other"), &who), KEYBOOK_OK);
    chan_keys_silence_step(test, CHANNELS_KEY_SET);
    CHECK_EQ_I64(test, keybook_back(&silence_book, name, &who), KEYBOOK_OK);
    chan_keys_silence_step(test, CHANNELS_KEY_BACK);
    CHECK_EQ_I64(test, keybook_remove(&silence_book, name, &who), KEYBOOK_OK);
    chan_keys_silence_step(test, CHANNELS_KEY_REMOVED);
    CHECK_EQ_U64(test, chan_keys_unapplied_count(chan_keys_bench_state()), 0);
}

static void t_chan_keys_silence_a_value_written_in_the_chat_is_not_repeated(ctest_t *test) {
    static const char *const shapes[] = {"{\"key\":\"%s\"}", "{\"%s\":1}", "\"%s\"", "%s", "{\"key\":{\"a\":[\"%s\"]}}"};
    char args[SILENCE_ARGS];
    CHECK(test, chan_keys_bench_open(&silence_bench));
    chan_keys_bench_seed_people();
    for (size_t index = 0u; index < sizeof shapes / sizeof shapes[0]; index++) {
        const char *place = strstr(shapes[index], "%s");
        CHECK(test, place != NULL);
        if (place == NULL) return;
        (void)snprintf(args, sizeof args, "%.*s%s%s", (int)(place - shapes[index]), shapes[index], SILENCE_MARK, place + 2);
        CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&silence_bench, args), EVTEST_OK);
        CHECK_EQ_U64(test, silence_bench.is_error, 1);
        CHECK_EQ_U64(test, silence_bench.replies, 1);
        CHECK(test, !chan_keys_silence_outputs_broken());
        CHECK(test, !chan_keys_silence_broken(chan_keys_bench_state(), sizeof(chan_keys_state)));
    }
}

CTEST_SUITE("chan_keys_silence",
            {"a_marked_value_is_in_no_record_answer_or_state",
             t_chan_keys_silence_a_marked_value_is_in_no_record_answer_or_state},
            {"a_value_written_in_the_chat_is_not_repeated",
             t_chan_keys_silence_a_value_written_in_the_chat_is_not_repeated})
