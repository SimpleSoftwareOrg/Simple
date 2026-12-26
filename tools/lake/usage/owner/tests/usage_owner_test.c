#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/owner/usage_owner.h"

static usage_owners owners;
static char text[(USAGE_OWNERS + 1) * 32];

static usage_owners_rc reads(const char *table) {
    return usage_owners_read(&owners, core_str_from_cstr(table));
}

static const char *owner_of(const char *session) {
    const char *account = usage_owner_of(&owners, session);
    return account == NULL ? "nobody" : account;
}

static void check_refused(ctest_t *test, const char *table, usage_owners_rc result, uint32_t line) {
    CHECK_EQ_U64(test, reads(table), result);
    CHECK_EQ_U64(test, owners.line, line);
    CHECK_EQ_U64(test, owners.count, 0);
}

static void t_a_session_finds_its_account(ctest_t *test) {
    CHECK_EQ_U64(test, reads("s-1\tamber\tapp\ns-10\tbirch\tpin\ns-2\tcedar\tapp\n"), USAGE_OWNERS_OK);
    CHECK_EQ_STR(test, owner_of("s-1"), "amber");
    CHECK_EQ_STR(test, owner_of("s-10"), "birch");
    CHECK_EQ_STR(test, owner_of("s-2"), "cedar");
    CHECK_EQ_STR(test, owner_of("s-"), "nobody");
    CHECK_EQ_STR(test, owner_of("s-11"), "nobody");
    CHECK_EQ_STR(test, owner_of("s-3"), "nobody");
    CHECK_EQ_STR(test, owner_of(""), "nobody");
}

static void t_an_empty_table_knows_nobody(ctest_t *test) {
    CHECK_EQ_U64(test, reads(""), USAGE_OWNERS_OK);
    CHECK_EQ_STR(test, owner_of("s-1"), "nobody");
}

static void t_an_unsorted_or_repeated_session_is_refused(ctest_t *test) {
    check_refused(test, "s-2\tamber\tapp\ns-1\tamber\tapp\n", USAGE_OWNERS_UNSORTED, 2);
    check_refused(test, "s-1\tamber\tapp\ns-1\tbirch\tpin\n", USAGE_OWNERS_UNSORTED, 2);
}

static void t_a_malformed_line_is_refused(ctest_t *test) {
    static const char *const wrong[] = {
        "\n",
        "s-1\n",
        "s-1\tamber\n",
        "s-1\tamber\t\n",
        "\tamber\tapp\n",
        "s-1\t\tapp\n",
        "s-1\tamber\tapp",
        "s-1\tamber\tapp\tmore\n",
        "s-1\tamb\x7f\tapp\n",
        "s-1\tamb\xc3\xa4\tapp\n",
        "s-1\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\tapp\n",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\tamber\tapp\n",
        "s-1\tamber\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n",
    };
    uint32_t index;
    for (index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        check_refused(test, wrong[index], USAGE_OWNERS_MALFORMED, 1);
    }
    CHECK_EQ_U64(test, reads("s-1\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\tapp\n"), USAGE_OWNERS_OK);
}

static void t_4096_sessions_fit_and_one_more_does_not(ctest_t *test) {
    size_t length = 0;
    uint32_t index;
    char session[16];
    for (index = 0; index < USAGE_OWNERS; index++) {
        length += (size_t)snprintf(text + length, sizeof text - length, "s-%05u\ta-%05u\tapp\n", index, index);
    }
    CHECK_EQ_U64(test, reads(text), USAGE_OWNERS_OK);
    for (index = 0; index < USAGE_OWNERS; index += 7) {
        (void)snprintf(session, sizeof session, "s-%05u", index);
        CHECK_EQ_STR(test, owner_of(session) + 2, session + 2);
    }
    CHECK_EQ_STR(test, owner_of("s-04095"), "a-04095");
    (void)snprintf(text + length, sizeof text - length, "t\tamber\tapp\n");
    check_refused(test, text, USAGE_OWNERS_FULL, USAGE_OWNERS + 1);
}

CTEST_SUITE("usage_owner", {"a_session_finds_its_account", t_a_session_finds_its_account},
            {"an_empty_table_knows_nobody", t_an_empty_table_knows_nobody},
            {"an_unsorted_or_repeated_session_is_refused", t_an_unsorted_or_repeated_session_is_refused},
            {"a_malformed_line_is_refused", t_a_malformed_line_is_refused},
            {"4096_sessions_fit_and_one_more_does_not", t_4096_sessions_fit_and_one_more_does_not})
