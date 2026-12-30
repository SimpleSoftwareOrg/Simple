#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/task/task_keep/tests/task_bench.h"

enum { LONG_ARGS = 512, TITLE_AT = 22, LONGEST_TITLE = 200 };

typedef struct bad_case {
    const char *args;
    const char *said;
} bad_case;

static const char ISSUE_WRONG[] = "issue must be an integer from 1 to 99999999";
static const char TITLE_WRONG[] = "title must be a string of 1 to 200 bytes";
static const char NOT_OBJECT[] = "the arguments must be a JSON object";
static const char TITLE_HEAD[] = "{\"issue\":99999999,\"title\":\"";

static const bad_case BAD[] = {
    {"{\"title\":\"t\"}", "issue is required"},
    {"{\"issue\":0,\"title\":\"t\"}", ISSUE_WRONG},
    {"{\"issue\":100000000,\"title\":\"t\"}", ISSUE_WRONG},
    {"{\"issue\":-1,\"title\":\"t\"}", ISSUE_WRONG},
    {"{\"issue\":\"279\",\"title\":\"t\"}", ISSUE_WRONG},
    {"{\"issue\":1.5,\"title\":\"t\"}", ISSUE_WRONG},
    {"{\"issue\":279}", "title is required"},
    {"{\"issue\":279,\"title\":\"\"}", TITLE_WRONG},
    {"{\"issue\":279,\"title\":7}", TITLE_WRONG},
    {"{\"issue\":279,\"title\":\"t\",\"extra\":1}", "unknown argument; the arguments are issue and title"},
    {"[1]", NOT_OBJECT},
    {"nope", NOT_OBJECT},
};

static char long_args[LONG_ARGS];

static const char *titled(uint32_t title_bytes) {
    size_t head = strlen(TITLE_HEAD);
    memset(long_args, 0, sizeof long_args);
    memcpy(long_args, TITLE_HEAD, head);
    memset(long_args + head, 'a', title_bytes);
    memcpy(long_args + head + title_bytes, "\"}", 2);
    return long_args;
}

static bool refused_with(uint32_t which, const char *args, const char *said) {
    if (task_bench_call(TASK_TOOL_ADD, which, core_str_from_cstr(args)) != EVTEST_OK) return false;
    if (evtest_output_count(task_bench_get()) != 1u || task_bench_count(TASK_ASKED) != 0u) return false;
    return task_bench_says(task_bench_conn(which), 1, said);
}

static void t_bad_arguments_are_refused(ctest_t *test) {
    CHECK(test, task_bench_open());
    for (uint32_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, refused_with(index + 1u, BAD[index].args, BAD[index].said));
    }
    CHECK(test, refused_with(TITLE_AT, titled(LONGEST_TITLE + 1), TITLE_WRONG));
}

static void t_widest_arguments_are_taken(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    task_asked got;
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, task_bench_call(TASK_TOOL_ADD, 1, core_str_from_cstr(titled(LONGEST_TITLE))), EVTEST_OK);
    CHECK(test, task_bench_output(TASK_ASKED, 0, &head, &payload));
    if (payload == NULL) return;
    memcpy(&got, payload, sizeof got);
    CHECK_EQ_U64(test, got.issue_ref_bytes, 8);
    CHECK_EQ_U64(test, got.title_bytes, LONGEST_TITLE);
    CHECK(test, memcmp(payload + TASK_ASKED_BYTES, "99999999", 8) == 0);
    CHECK(test, task_bench_says(task_bench_conn(1), 0, "created task 1 for issue 99999999"));
}

static void t_a_worker_gets_no_answer(ctest_t *test) {
    CHECK(test, task_bench_open());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, task_bench_call_as(caller, TASK_TOOL_ADD, caller, core_str_from_cstr("{\"issue\":279,\"title\":\"t\"}")), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 0);
    }
}

CTEST_SUITE("task_ask_args",
            {"bad_arguments_are_refused", t_bad_arguments_are_refused},
            {"widest_arguments_are_taken", t_widest_arguments_are_taken},
            {"a_worker_gets_no_answer", t_a_worker_gets_no_answer})
