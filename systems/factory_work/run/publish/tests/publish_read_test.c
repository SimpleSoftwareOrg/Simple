#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/publish/publish.h"

enum { REF_ROOM = 200 };

static const char commit[] = "0123456789abcdef0123456789abcdef01234567";
static const char name[] = "576-7-1234abcd";

static bool ref_reads(const char *tail) {
    char line[REF_ROOM];
    char head[PUBLISH_HEAD_HEX] = {0};
    size_t len = strlen(tail);
    memcpy(line, commit, PUBLISH_HEAD_HEX);
    memcpy(line + PUBLISH_HEAD_HEX, tail, len);
    if (!publish_read_ref((const unsigned char *)line, PUBLISH_HEAD_HEX + len, name, head)) return false;
    return memcmp(head, commit, sizeof head) == 0;
}

static bool number_is(const char *text, uint32_t want) {
    uint32_t number = UINT32_MAX;
    return publish_read_number((const unsigned char *)text, strlen(text), &number) && number == want;
}

static bool number_refused(const char *text) {
    uint32_t number = 1;
    return !publish_read_number((const unsigned char *)text, strlen(text), &number) && number == 1u;
}

static void t_only_the_asked_branch_is_read(ctest_t *test) {
    CHECK(test, ref_reads("\trefs/heads/agent/576-7-1234abcd\n"));
    CHECK(test, !ref_reads("\trefs/heads/agent/576-7-1234abcd"));
    CHECK(test, !ref_reads("\trefs/heads/agent/576-7-1234abce\n"));
    CHECK(test, !ref_reads("\trefs/heads/agent/576-7-1234abcd2\n"));
    CHECK(test, !ref_reads(" refs/heads/agent/576-7-1234abcd\n"));
    CHECK(test, !ref_reads("\trefs/heads/x/refs/heads/agent/576-7-1234abcd\n"));
    CHECK(test, !ref_reads("\trefs/heads/agent/576-7-1234abcd\n\n"));
    CHECK(test, !ref_reads(""));
}

static void t_a_head_is_one_commit_line(ctest_t *test) {
    char head[PUBLISH_HEAD_HEX] = {0};
    CHECK(test, publish_read_head((const unsigned char *)"0123456789abcdef0123456789abcdef01234567\n", 41u, head));
    CHECK(test, memcmp(head, commit, sizeof head) == 0);
    CHECK(test, !publish_read_head((const unsigned char *)commit, 40u, head));
    CHECK(test, !publish_read_head((const unsigned char *)"0123456789ABCDEF0123456789abcdef01234567\n", 41u, head));
}

static void t_numbers_are_plain_decimals(ctest_t *test) {
    CHECK(test, number_is("0", 0u));
    CHECK(test, number_is("77\n", 77u));
    CHECK(test, number_is("999999999", 999999999u));
}

static void t_other_numbers_are_refused(ctest_t *test) {
    CHECK(test, number_refused(""));
    CHECK(test, number_refused("\n"));
    CHECK(test, number_refused("x"));
    CHECK(test, number_refused("07"));
    CHECK(test, number_refused("-1"));
    CHECK(test, number_refused("7 "));
    CHECK(test, number_refused("77\n78\n"));
    CHECK(test, number_refused("1000000000"));
}

CTEST_SUITE("publish_read",
            {"only_the_asked_branch_is_read", t_only_the_asked_branch_is_read},
            {"a_head_is_one_commit_line", t_a_head_is_one_commit_line},
            {"numbers_are_plain_decimals", t_numbers_are_plain_decimals},
            {"other_numbers_are_refused", t_other_numbers_are_refused})
