#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/task/task_keep/tests/task_bench.h"

enum { TAIL_279 = 48, ROWS_FULL = 64, LISTING_PAST_RING = 9, DIGIT_AT = 9 };

static const char ADD_ONE[] = "{\"issue\":0,\"title\":\"t\"}";
static const char DIGITS[] = "0123456789";
static const char ADD_279[] = "{\"issue\":279,\"title\":\"Add the tasks module\"}";
static const char ADD_280[] = "{\"issue\":280,\"title\":\"Serve the skeleton screen\"}";
static const char ADD_281[] = "{\"issue\":281,\"title\":\"Third task\"}";
static const char TEXT_279[] = "279SimpleSoftwareOrg/juimainAdd the tasks module";
static const char LIST_THREE[] = "task 1: issue 279: Add the tasks module\n"
                                 "task 2: issue 280: Serve the skeleton screen\n"
                                 "task 3: issue 281: Third task";

static task_book full_book;

static evtest_rc add(uint32_t which, const char *args) {
    return task_bench_call(TASK_TOOL_ADD, which, core_str_from_cstr(args));
}

static evtest_rc status(uint32_t which) {
    return task_bench_call(TASK_TOOL_STATUS, which, core_str_from_cstr("{}"));
}

static task_asked asked_279(void) {
    task_asked asked = {.caller_id = TASK_BENCH_PERSON, .issue_ref_bytes = 3, .repo_bytes = 21, .branch_bytes = 4,
                        .title_bytes = 20, .priority = TASK_PRIORITY_NORMAL, .source = TASK_SOURCE_CLI};
    return asked;
}

static bool asked_is_279(const ev_head *head, const unsigned char *payload) {
    task_asked want = asked_279();
    if (head->len != TASK_ASKED_BYTES + TAIL_279) return false;
    return memcmp(payload, &want, sizeof want) == 0 && memcmp(payload + TASK_ASKED_BYTES, TEXT_279, TAIL_279) == 0;
}

static bool created_is_279(const ev_head *head, const unsigned char *payload, uint64_t asked_seq) {
    task_created got;
    if (head->len != TASK_CREATED_BYTES + TAIL_279 || head->cause != asked_seq) return false;
    memcpy(&got, payload, sizeof got);
    if (got.task_id != 1u || got.request_seq != asked_seq || got.caller_id != TASK_BENCH_PERSON) return false;
    return memcmp(payload + TASK_CREATED_BYTES, TEXT_279, TAIL_279) == 0;
}

static bool book_holds(uint32_t count, uint32_t refused) {
    const task_book *book = task_bench_book();
    return book != NULL && book->count == count && book->refused == refused;
}

static void t_status_with_no_tasks_says_no_tasks(ctest_t *test) {
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, status(1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 1);
    CHECK(test, task_bench_says(task_bench_conn(1), 0, "no tasks"));
}

static void t_add_gives_asked_created_and_reply(ctest_t *test) {
    ev_head asked_head;
    ev_head created_head;
    const unsigned char *asked = NULL;
    const unsigned char *created = NULL;
    uint64_t call_seq;
    CHECK(test, task_bench_open());
    call_seq = evtest_next_seq(task_bench_get());
    CHECK_EQ_I64(test, add(1, ADD_279), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 3);
    CHECK(test, task_bench_output(TASK_ASKED, 0, &asked_head, &asked));
    CHECK(test, task_bench_output(TASK_CREATED, 0, &created_head, &created));
    if (asked == NULL || created == NULL) return;
    CHECK(test, asked_is_279(&asked_head, asked));
    CHECK_EQ_U64(test, asked_head.cause, call_seq);
    CHECK(test, created_is_279(&created_head, created, asked_head.seq));
    CHECK(test, task_bench_says(task_bench_conn(1), 0, "created task 1 for issue 279"));
}

static void t_three_adds_are_listed_in_order(ctest_t *test) {
    const task_book *book;
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, add(1, ADD_279), EVTEST_OK);
    CHECK_EQ_I64(test, add(2, ADD_280), EVTEST_OK);
    CHECK_EQ_I64(test, add(3, ADD_281), EVTEST_OK);
    CHECK_EQ_I64(test, status(4), EVTEST_OK);
    CHECK(test, task_bench_says(task_bench_conn(4), 0, LIST_THREE));
    CHECK_EQ_I64(test, task_bench_refold(), EVTEST_OK);
    book = task_bench_book();
    CHECK(test, book != NULL && book->count == 3 && book->last_id == 3);
    CHECK_EQ_I64(test, status(5), EVTEST_OK);
    CHECK(test, task_bench_says(task_bench_conn(5), 0, LIST_THREE));
}

static void t_duplicate_issue_is_refused(ctest_t *test) {
    ev_head asked_head;
    ev_head refused_head;
    const unsigned char *asked = NULL;
    const unsigned char *refused = NULL;
    task_refused want = {.task_id = 0, .reason = TASK_REFUSED_DUPLICATE};
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, add(1, ADD_279), EVTEST_OK);
    CHECK_EQ_I64(test, add(2, ADD_279), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 3);
    CHECK(test, task_bench_output(TASK_ASKED, 0, &asked_head, &asked));
    CHECK(test, task_bench_output(TASK_REFUSED, 0, &refused_head, &refused));
    CHECK(test, refused != NULL && refused_head.len == TASK_REFUSED_BYTES);
    if (refused == NULL) return;
    want.request_seq = asked_head.seq;
    CHECK(test, memcmp(refused, &want, sizeof want) == 0);
    CHECK(test, task_bench_says(task_bench_conn(2), 1, "refused: issue 279 already has task 1"));
    CHECK(test, book_holds(1, 1));
}

static void fill_full_book(void) {
    memset(&full_book, 0, sizeof full_book);
    full_book.count = ROWS_FULL;
    full_book.last_id = ROWS_FULL;
    for (uint32_t index = 0; index < ROWS_FULL; index++) {
        full_book.rows[index].task_id = index + 1u;
        full_book.rows[index].issue_bytes = 1;
        full_book.rows[index].title_bytes = 1;
        full_book.rows[index].issue[0] = 'x';
        full_book.rows[index].title[0] = 't';
    }
}

static void t_full_book_is_refused(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    task_refused got;
    fill_full_book();
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, task_bench_preset(&full_book), EVTEST_OK);
    CHECK_EQ_I64(test, add(1, ADD_279), EVTEST_OK);
    CHECK(test, task_bench_output(TASK_REFUSED, 0, &head, &payload));
    if (payload == NULL) return;
    memcpy(&got, payload, sizeof got);
    CHECK_EQ_U64(test, got.reason, TASK_REFUSED_CAPACITY);
    CHECK(test, task_bench_says(task_bench_conn(1), 1, "refused: the factory holds 64 tasks, its limit"));
}

static void t_direct_asked_gets_no_reply(ctest_t *test) {
    task_asked asked = asked_279();
    ev_head head;
    const unsigned char *payload = NULL;
    task_created got;
    uint64_t input_seq;
    CHECK(test, task_bench_open());
    input_seq = evtest_next_seq(task_bench_get());
    CHECK_EQ_I64(test, task_bench_asked(&asked, core_str_from_cstr(TEXT_279)), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 1);
    CHECK(test, task_bench_output(TASK_CREATED, 0, &head, &payload));
    if (payload == NULL) return;
    memcpy(&got, payload, sizeof got);
    CHECK_EQ_U64(test, got.request_seq, input_seq);
    CHECK_EQ_U64(test, task_bench_count(TASK_CALL_REPLY), 0);
}

static void t_ring_wraps_after_eight(ctest_t *test) {
    char args[64];
    CHECK(test, task_bench_open());
    for (uint32_t issue = 1; issue <= LISTING_PAST_RING; issue++) {
        memcpy(args, ADD_ONE, sizeof ADD_ONE);
        args[DIGIT_AT] = DIGITS[issue];
        CHECK_EQ_I64(test, add(issue, args), EVTEST_OK);
        CHECK_EQ_U64(test, task_bench_count(TASK_CALL_REPLY), 1);
    }
    CHECK(test, task_bench_says(task_bench_conn(LISTING_PAST_RING), 0, "created task 9 for issue 9"));
}

static void t_other_tools_are_silent(ctest_t *test) {
    CHECK(test, task_bench_open());
    CHECK_EQ_I64(test, task_bench_call(2, 1, core_str_from_cstr("{}")), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 0);
}

static void t_a_worker_gets_no_answer(ctest_t *test) {
    CHECK(test, task_bench_open());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, task_bench_call_as(caller, TASK_TOOL_STATUS, caller, core_str_from_cstr("{}")), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(task_bench_get()), 0);
    }
}

CTEST_SUITE("task_keep",
            {"status_with_no_tasks_says_no_tasks", t_status_with_no_tasks_says_no_tasks},
            {"add_gives_asked_created_and_reply", t_add_gives_asked_created_and_reply},
            {"three_adds_are_listed_in_order", t_three_adds_are_listed_in_order},
            {"duplicate_issue_is_refused", t_duplicate_issue_is_refused},
            {"full_book_is_refused", t_full_book_is_refused},
            {"direct_asked_gets_no_reply", t_direct_asked_gets_no_reply},
            {"ring_wraps_after_eight", t_ring_wraps_after_eight},
            {"other_tools_are_silent", t_other_tools_are_silent},
            {"a_worker_gets_no_answer", t_a_worker_gets_no_answer})
