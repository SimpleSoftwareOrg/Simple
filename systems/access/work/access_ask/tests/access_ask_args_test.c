#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static void check_bad_arg(ctest_t *test, uint16_t tool, const char *json, const char *expected) {
    access_answered answer;
    const unsigned char *tail = NULL;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, &tail));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_BAD_ARGUMENTS);
    CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_REFUSED);
    CHECK_EQ_U64(test, answer.text_bytes, strlen(expected));
    CHECK(test, memcmp(tail, expected, strlen(expected)) == 0);
}

static void check_broken_kit(ctest_t *test, uint16_t tool, const char *json) {
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_BROKEN);
    CHECK_EQ_U64(test, answer.text_bytes, 0);
}

static access_ask_book direct_book;

static void check_direct_broken(ctest_t *test, const access_ask_scene *scene, const call_request *call) {
    access_answered answer;
    CHECK(test, access_ask_bench_direct(scene, call, &direct_book));
    CHECK_EQ_U64(test, direct_book.reserves, 1);
    CHECK_EQ_U64(test, direct_book.commits, 1);
    CHECK_EQ_U64(test, direct_book.slots[0].kind, ACCESS_KIND_WORK_ANSWERED);
    CHECK_EQ_U64(test, direct_book.slots[0].len, ACCESS_ANSWERED_BYTES);
    memcpy(&answer, direct_book.slots[0].bytes, sizeof answer);
    CHECK_EQ_U64(test, answer.outcome, ACCESS_BROKEN);
}

static void check_no_answer_send(ctest_t *test, const call_request *call) {
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_send(call, "{}", 2, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 0);
}

static void check_no_answer_direct(ctest_t *test, const call_request *call, uint32_t tail_bytes) {
    access_ask_scene scene = {
        .tail = (const unsigned char *)"{}",
        .tail_bytes = tail_bytes,
        .time_us = ACCESS_ASK_BENCH_T0,
        .with_scratch = true,
        .missing = ACCESS_ASK_BENCH_MISSING_NONE,
    };
    CHECK(test, access_ask_bench_direct(&scene, call, &direct_book));
    CHECK_EQ_U64(test, direct_book.reserves, 0);
    CHECK_EQ_U64(test, direct_book.commits, 0);
}

static void t_bad_arguments_are_named_people(ctest_t *test) {
    check_bad_arg(test, 0, "{\"after\":-1}", "after must be an integer from 0 to 9223372036854775807");
    check_bad_arg(test, 0, "{\"after\":9223372036854775808}", "after must be an integer from 0 to 9223372036854775807");
    check_bad_arg(test, 0, "{\"after\":\"1\"}", "after must be an integer from 0 to 9223372036854775807");
    check_bad_arg(test, 0, "{\"x\":1}", "unknown argument; the argument is after");
    check_bad_arg(test, 2, "{\"x\":1}", "unknown argument; this takes none");
    check_bad_arg(test, 3, "{\"after\":5}", "unknown argument; this takes none");
    check_bad_arg(test, 4, "{}", "invitation is required");
    check_bad_arg(test, 4, "{\"invitation\":0}", "invitation must be an integer from 1 to 4294967295");
    check_bad_arg(test, 4, "{\"invitation\":4294967296}", "invitation must be an integer from 1 to 4294967295");
    check_bad_arg(test, 4, "{\"invitation\":\"1\"}", "invitation must be an integer from 1 to 4294967295");
    check_bad_arg(test, 4, "{\"x\":1}", "unknown argument; the argument is invitation");
    check_bad_arg(test, 5, "{}", "person is required");
    check_bad_arg(test, 5, "{\"person\":0}", "person must be an integer from 1 to 4294967295");
    check_bad_arg(test, 5, "{\"person\":4294967296}", "person must be an integer from 1 to 4294967295");
    check_bad_arg(test, 5, "{\"person\":\"1\"}", "person must be an integer from 1 to 4294967295");
    check_bad_arg(test, 5, "{\"x\":1}", "unknown argument; the argument is person");
    check_bad_arg(test, 7, "{\"person\":1}", "project is required");
    check_bad_arg(test, 7, "{\"person\":1,\"project\":0}", "project must be an integer from 1 to 4294967295");
    check_bad_arg(test, 7, "{\"person\":1,\"project\":4294967296}", "project must be an integer from 1 to 4294967295");
    check_bad_arg(test, 7, "{\"person\":1,\"project\":\"1\"}", "project must be an integer from 1 to 4294967295");
    check_bad_arg(test, 7, "{\"x\":1}", "unknown argument; the arguments are person and project");
}

static void t_bad_arguments_are_named_own_and_acts(ctest_t *test) {
    check_bad_arg(test, 10, "{}", "passkey is required");
    check_bad_arg(test, 10, "{\"passkey\":0}", "passkey must be an integer from 1 to 4294967295");
    check_bad_arg(test, 10, "{\"passkey\":4294967296}", "passkey must be an integer from 1 to 4294967295");
    check_bad_arg(test, 10, "{\"passkey\":\"1\"}", "passkey must be an integer from 1 to 4294967295");
    check_bad_arg(test, 10, "{\"x\":1}", "unknown argument; the argument is passkey");
    check_bad_arg(test, 12, "{}", "session is required");
    check_bad_arg(test, 12, "{\"session\":0}", "session must be an integer from 1 to 4294967295");
    check_bad_arg(test, 12, "{\"session\":4294967296}", "session must be an integer from 1 to 4294967295");
    check_bad_arg(test, 12, "{\"session\":\"1\"}", "session must be an integer from 1 to 4294967295");
    check_bad_arg(test, 12, "{\"x\":1}", "unknown argument; the argument is session");
    check_bad_arg(test, 14, "{}", "act is required");
    check_bad_arg(test, 14, "{\"act\":0}", "act must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 14, "{\"act\":9223372036854775808}", "act must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 14, "{\"act\":\"1\"}", "act must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 14, "{\"x\":1}", "unknown argument; the argument is act");
}

static void t_bad_arguments_are_named_openers_and_content(ctest_t *test) {
    const char *public_error = "public_part must be age1pq1 and then small letters and digits, at most 2560 bytes";
    check_bad_arg(test, 17, "{\"public_part\":\"age1pq1abc\"}", "machine is required");
    check_bad_arg(test, 17, "{\"machine\":-1,\"public_part\":\"age1pq1abc\"}", "machine must be an integer from 0 to 65535");
    check_bad_arg(test, 17, "{\"machine\":65536,\"public_part\":\"age1pq1abc\"}", "machine must be an integer from 0 to 65535");
    check_bad_arg(test, 17, "{\"machine\":\"1\",\"public_part\":\"age1pq1abc\"}", "machine must be an integer from 0 to 65535");
    check_bad_arg(test, 17, "{\"machine\":15}", "public_part is required");
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":1}", public_error);
    check_bad_arg(test, 17, "{\"x\":1}", "unknown argument; the arguments are machine and public_part");
    check_bad_arg(test, 18, "{\"why\":\"gone\"}", "opener is required");
    check_bad_arg(test, 18, "{\"opener\":0,\"why\":\"gone\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 18, "{\"opener\":33,\"why\":\"gone\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 18, "{\"opener\":\"1\",\"why\":\"gone\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 18, "{\"opener\":4}", "why is required");
    check_bad_arg(test, 18, "{\"opener\":4,\"why\":\"lost\"}", "why must be gone or stolen");
    check_bad_arg(test, 18, "{\"opener\":4,\"why\":1}", "why must be gone or stolen");
    check_bad_arg(test, 18, "{\"x\":1}", "unknown argument; the arguments are opener and why");
}

static void t_bad_arguments_are_named_paper(ctest_t *test) {
    const char *public_error = "public_part must be age1pq1 and then small letters and digits, at most 2560 bytes";
    check_bad_arg(test, 19, "{\"public_part\":\"age1pq1abc\"}", "opener is required");
    check_bad_arg(test, 19, "{\"opener\":0,\"public_part\":\"age1pq1abc\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 19, "{\"opener\":33,\"public_part\":\"age1pq1abc\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 19, "{\"opener\":\"1\",\"public_part\":\"age1pq1abc\"}", "opener must be an integer from 1 to 32");
    check_bad_arg(test, 19, "{\"opener\":2}", "public_part is required");
    check_bad_arg(test, 19, "{\"opener\":2,\"public_part\":1}", public_error);
    check_bad_arg(test, 19, "{\"x\":1}", "unknown argument; the arguments are opener and public_part");
}

static void t_bad_arguments_are_named_content(ctest_t *test) {
    check_bad_arg(test, 20, "{\"system\":1,\"why\":\"find\"}", "event is required");
    check_bad_arg(test, 20, "{\"event\":0,\"system\":1,\"why\":\"find\"}", "event must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 20, "{\"event\":9223372036854775808,\"system\":1,\"why\":\"find\"}", "event must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 20, "{\"event\":\"1\",\"system\":1,\"why\":\"find\"}", "event must be an integer from 1 to 9223372036854775807");
    check_bad_arg(test, 20, "{\"event\":1,\"why\":\"find\"}", "system is required");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":0,\"why\":\"find\"}", "system must be an integer from 1 to 16");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":17,\"why\":\"find\"}", "system must be an integer from 1 to 16");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":\"1\",\"why\":\"find\"}", "system must be an integer from 1 to 16");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1,\"kind\":-1,\"why\":\"find\"}", "kind must be an integer from 0 to 65534");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1,\"kind\":65535,\"why\":\"find\"}", "kind must be an integer from 0 to 65534");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1,\"kind\":\"1\",\"why\":\"find\"}", "kind must be an integer from 0 to 65534");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1}", "why is required");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1,\"why\":\"lost\"}", "why must be find, complaint or check");
    check_bad_arg(test, 20, "{\"event\":1,\"system\":1,\"why\":1}", "why must be find, complaint or check");
    check_bad_arg(test, 20, "{\"x\":1}", "unknown argument; the arguments are event, system, kind and why");
}

static void t_public_part_boundaries(ctest_t *test) {
    const char *public_error = "public_part must be age1pq1 and then small letters and digits, at most 2560 bytes";
    static char good_public[2650];
    static char long_public[2650];
    access_answered answer;
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1abc\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1abcd\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1pq2a\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1A\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1_\"}", public_error);
    check_bad_arg(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1-\"}", public_error);
    memcpy(good_public, "{\"machine\":15,\"public_part\":\"age1pq1", 36);
    memset(good_public + 36, 'a', 2553);
    memcpy(good_public + 36 + 2553, "\"}", 3);
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 17, good_public), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    memcpy(long_public, "{\"machine\":15,\"public_part\":\"age1pq1", 36);
    memset(long_public + 36, 'a', 2554);
    memcpy(long_public + 36 + 2554, "\"}", 3);
    check_bad_arg(test, 17, long_public, public_error);
}

static void t_broken_calls_are_broken(ctest_t *test) {
    call_request good = access_ask_bench_make(1, CALL_CALLER_PERSON, 0, 2);
    call_request bad_len = good;
    access_answered answer;
    access_ask_scene scene = {.tail = (const unsigned char *)"{}", .tail_bytes = 2, .time_us = ACCESS_ASK_BENCH_T0,
                              .with_scratch = true, .missing = ACCESS_ASK_BENCH_MISSING_NONE};
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 0, "{}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_LIST);
    check_broken_kit(test, 21, "{}");
    check_broken_kit(test, 159, "{}");
    check_broken_kit(test, 0, "[]");
    check_broken_kit(test, 0, "{");
    bad_len.args_bytes = 1;
    check_direct_broken(test, &scene, &bad_len);
    bad_len.args_bytes = 3;
    check_direct_broken(test, &scene, &bad_len);
    bad_len.args_bytes = 0;
    check_direct_broken(test, &scene, &bad_len);
    scene.with_scratch = false;
    check_direct_broken(test, &scene, &good);
    scene.with_scratch = true;
    for (uint8_t missing = 0; missing < 9u; missing++) {
        scene.missing = missing;
        check_direct_broken(test, &scene, &good);
    }
}

static void t_envelope_send_out_of_range(ctest_t *test) {
    call_request good = access_ask_bench_make(1, CALL_CALLER_PERSON, 0, 2);
    call_request bad = good;
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_send(&good, "{}", 2, false), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_LIST);
    bad.ticket.caller = 0;
    check_no_answer_send(test, &bad);
    bad.ticket.caller = 6;
    check_no_answer_send(test, &bad);
    bad = good;
    bad.address.system = 0;
    check_no_answer_send(test, &bad);
    bad.address.system = 17;
    check_no_answer_send(test, &bad);
    bad = good;
    bad.address.slot = 0;
    check_no_answer_send(test, &bad);
    bad.address.slot = 6;
    check_no_answer_send(test, &bad);
    bad = good;
    bad.ticket.tool = 160;
    check_no_answer_send(test, &bad);
}

static void t_envelope_direct_out_of_range(ctest_t *test) {
    call_request good = access_ask_bench_make(1, CALL_CALLER_PERSON, 0, 2);
    call_request bad = good;
    bad.ticket.reserved = 1;
    check_no_answer_direct(test, &bad, 2);
    bad = good;
    bad.args_bytes = 65473;
    check_no_answer_direct(test, &bad, 65473);
}

CTEST_SUITE("access_ask_args",
            {"bad_arguments_are_named_people", t_bad_arguments_are_named_people},
            {"bad_arguments_are_named_own_and_acts", t_bad_arguments_are_named_own_and_acts},
            {"bad_arguments_are_named_openers_and_content", t_bad_arguments_are_named_openers_and_content},
            {"bad_arguments_are_named_paper", t_bad_arguments_are_named_paper},
            {"bad_arguments_are_named_content", t_bad_arguments_are_named_content},
            {"public_part_boundaries", t_public_part_boundaries},
            {"broken_calls_are_broken", t_broken_calls_are_broken},
            {"envelope_send_out_of_range", t_envelope_send_out_of_range},
            {"envelope_direct_out_of_range", t_envelope_direct_out_of_range})
