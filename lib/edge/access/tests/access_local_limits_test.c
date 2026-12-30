#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { LONGEST_CREDENTIAL = 128, LONGEST_ADDRESS = 254, TOO_LONG = LONGEST_CREDENTIAL + 1, HEADER_ROOM = 256 };

static const char header_name[] = "Cf-Access-Jwt-Assertion: ";
static const char address[] = "worker@local";

static char header_line[HEADER_ROOM];
static char credential[TOO_LONG];
static edge_local_table table;
static edgekit_outcome outcome;

static void one_entry(uint16_t credential_bytes) {
    edge_local_entry *entry = &table.entries[0];
    memset(&table, 0, sizeof table);
    memset(credential, 'k', sizeof credential);
    memset(entry->token, 'k', credential_bytes < LONGEST_CREDENTIAL ? credential_bytes : LONGEST_CREDENTIAL);
    memcpy(entry->email, address, sizeof address - 1u);
    entry->token_len = credential_bytes;
    entry->email_len = sizeof address - 1u;
    table.count = 1;
}

static edge_rc presented(size_t bytes) {
    edgekit_form form = edgekit_forms[EDGEKIT_FORM_POST];
    size_t used = sizeof header_name - 1u;
    memset(header_line, 0, sizeof header_line);
    memcpy(header_line, header_name, used);
    memcpy(header_line + used, credential, bytes);
    memcpy(header_line + used + bytes, "\r\n", 2);
    form.headers = header_line;
    if (!edgekit_setup(EDGEKIT_NORMAL, EDGEKIT_MODE_ENFORCE) || !edgekit_build(&form, EDGEKIT_NONE)) {
        return EDGE_NEED_MORE;
    }
    edgekit_config()->local = &table;
    return edgekit_run(&outcome);
}

static void refused(ctest_t *test, size_t bytes) {
    CHECK_EQ_U64(test, presented(bytes), EDGE_REFUSED);
    CHECK_EQ_U64(test, outcome.refused.reason, HTTP_REFUSED_FORGED);
    CHECK_EQ_U64(test, outcome.refused.status, 403);
    CHECK_EQ_U64(test, outcome.check.verdict, 8);
    CHECK_EQ_U64(test, outcome.check.identity, 0);
}

static void t_the_longest_credential_counts_to_its_last_sign(ctest_t *test) {
    one_entry(LONGEST_CREDENTIAL);
    CHECK_EQ_U64(test, presented(LONGEST_CREDENTIAL), EDGE_RECEIVED);
    CHECK(test, core_str_eq(outcome.email, core_str_from_cstr(address)));
    refused(test, LONGEST_CREDENTIAL - 1);
    refused(test, TOO_LONG);
    credential[LONGEST_CREDENTIAL - 1] = 'x';
    refused(test, LONGEST_CREDENTIAL);
}

static void t_the_first_sign_counts(ctest_t *test) {
    one_entry(LONGEST_CREDENTIAL);
    credential[0] = 'x';
    refused(test, LONGEST_CREDENTIAL);
}

static void t_an_entry_without_a_credential_opens_nothing(ctest_t *test) {
    one_entry(0);
    refused(test, 0);
    refused(test, 1);
}

static void t_an_entry_longer_than_its_room_opens_nothing(ctest_t *test) {
    one_entry(TOO_LONG);
    refused(test, TOO_LONG);
    refused(test, LONGEST_CREDENTIAL);
}

static void t_the_check_gives_no_times(ctest_t *test) {
    one_entry(LONGEST_CREDENTIAL);
    for (size_t bytes = LONGEST_CREDENTIAL - 1; bytes <= LONGEST_CREDENTIAL; bytes++) {
        CHECK_EQ_U64(test, presented(bytes), bytes == LONGEST_CREDENTIAL ? EDGE_RECEIVED : EDGE_REFUSED);
        CHECK_EQ_U64(test, outcome.check.times, 0);
        CHECK_EQ_I64(test, outcome.check.exp_utc, 0);
        CHECK_EQ_I64(test, outcome.check.nbf_utc, 0);
        CHECK_EQ_U64(test, outcome.kid.len, 0);
    }
}

static void t_the_longest_address_is_given_whole(ctest_t *test) {
    edge_local_entry *entry = &table.entries[0];
    one_entry(LONGEST_CREDENTIAL);
    memset(entry->email, 'a', sizeof entry->email);
    entry->email_len = LONGEST_ADDRESS;
    CHECK_EQ_U64(test, presented(LONGEST_CREDENTIAL), EDGE_RECEIVED);
    CHECK_EQ_MEM(test, outcome.email.ptr, outcome.email.len, entry->email, LONGEST_ADDRESS);
}

CTEST_SUITE("access_local_limits",
            {"the_longest_credential_counts_to_its_last_sign", t_the_longest_credential_counts_to_its_last_sign},
            {"the_first_sign_counts", t_the_first_sign_counts},
            {"an_entry_without_a_credential_opens_nothing", t_an_entry_without_a_credential_opens_nothing},
            {"an_entry_longer_than_its_room_opens_nothing", t_an_entry_longer_than_its_room_opens_nothing},
            {"the_check_gives_no_times", t_the_check_gives_no_times},
            {"the_longest_address_is_given_whole", t_the_longest_address_is_given_whole})
