#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/deskimage.h"
#include "tools/deskimage/fixture_expected_two.h"
#include "tools/deskimage/fixture_site_a.h"
#include "tools/deskimage/fixture_site_b.h"
#include "tools/deskimage/tests/deskimage_assert.h"
#include "tools/deskimage/tests/deskimage_kit.h"

static bool deskimage_cli_write_fixtures(deskimage_test_state *state, char **path_a, char **path_b) {
    if (!deskimage_test_write_bytes(0u, "site_a.playbook", deskimage_fixture_site_a,
                                    deskimage_fixture_site_a_len) ||
        !deskimage_test_write_bytes(1u, "site_b.playbook", deskimage_fixture_site_b,
                                    deskimage_fixture_site_b_len)) {
        return false;
    }
    *path_a = deskimage_test_path(state, 0u, "site_a.playbook");
    *path_b = deskimage_test_path(state, 1u, "site_b.playbook");
    return *path_a != NULL && *path_b != NULL;
}

static int deskimage_cli_run_pair(deskimage_test_state *state, char *path_a, char *path_b) {
    (void)state;
    char *arguments[9] = {
        "deskimage", "--interface", "deskguest0", "--resolver", "192.0.2.1", "--upstream",
        "192.0.2.53", path_a, path_b
    };
    deskimage_test_reset();
    return deskimage_test_cli(9, arguments);
}

static int deskimage_cli_run_single(char *path) {
    char *arguments[4] = {"deskimage", "--resolver", "192.0.2.1", path};
    deskimage_test_reset();
    return deskimage_test_cli(4, arguments);
}

static bool deskimage_cli_split_output(deskimage_test_state *state, deskimage_test_slice *nft,
                                       deskimage_test_slice *dns, deskimage_test_slice *counter) {
    return deskimage_test_split_sections(state->out_sink.data, nft, dns, counter);
}

static void deskimage_cli_t_two_playbooks_match_expected_output_and_structure(ctest_t *test) {
    static const char *const expected_hosts[] = {
        "media.site-a.example", "site-a.example", "site-b.example"
    };
    deskimage_assert_hosts hosts = {expected_hosts, 3u};
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK_EQ_I64(test, deskimage_cli_run_pair(state, path_a, path_b), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_MEM(test, state->out_sink.data, state->out_sink.length, deskimage_fixture_expected_two,
                 deskimage_fixture_expected_two_len);
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(nft, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK(test, deskimage_test_copy_slice(dns, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_nftables(test, state->scratch_a, "192.0.2.1");
    deskimage_assert_dnsmasq(test, state->scratch_b, &hosts, "192.0.2.53");
}

static void deskimage_cli_t_counter_script_writes_refused_file_from_text_output(ctest_t *test) {
    const char *answer = "table inet desk_guest {\n\tcounter refused_count {\n"
                         "\t\tpackets 17 bytes 1020\n\t}\n}\n";
    const char *expected = "refused_count 17 1020\n";
    int32_t exit_code = 0;
    uint32_t permissions = 0;
    bool is_regular = false;
    deskimage_test_reset();
    CHECK(test, deskimage_test_run_counter(answer, "run-desk-net", &exit_code));
    CHECK_EQ_I64(test, exit_code, 0);
    CHECK(test, deskimage_test_stat("run-desk-net", &permissions, &is_regular));
    CHECK_EQ_U64(test, permissions, 0755);
    CHECK(test, !is_regular);
    CHECK(test, deskimage_test_stat("run-desk-net/refused", &permissions, &is_regular));
    CHECK_EQ_U64(test, permissions, 0644);
    CHECK(test, is_regular);
    CHECK(test, deskimage_test_read_equals("run-desk-net/refused", expected, strlen(expected)));
    CHECK(test, deskimage_test_dir_only("run-desk-net", "refused"));
}

static void deskimage_cli_t_counter_script_refuses_missing_or_nondigit_line(ctest_t *test) {
    static const char *const answers[2] = {
        "table inet desk_guest {\n\tcounter refused_count {\n\t}\n}\n",
        "table inet desk_guest {\n\tcounter refused_count {\n\t\tpackets abc bytes 1020\n\t}\n}\n"
    };
    static const char *const names[2] = {"net-bad-0", "net-bad-1"};
    static const char *const refused[2] = {"net-bad-0/refused", "net-bad-1/refused"};
    for (uint32_t index = 0; index < 2u; index++) {
        int32_t exit_code = 0;
        uint32_t permissions = 0;
        bool is_regular = false;
        deskimage_test_reset();
        CHECK(test, deskimage_test_run_counter(answers[index], names[index], &exit_code));
        CHECK(test, exit_code != 0);
        CHECK(test, !deskimage_test_stat(refused[index], &permissions, &is_regular));
        CHECK(test, deskimage_test_dir_only(names[index], NULL));
    }
}

static bool deskimage_cli_exec_line_ok(const char *line, size_t length) {
    const char *expected = "ExecStart=/usr/local/libexec/desk-net-counter";
    if (length != strlen(expected) || memcmp(line, expected, length) != 0) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        if (line[index] == '\'' || line[index] == '"' || line[index] == '\\') {
            return false;
        }
    }
    return true;
}

static void deskimage_cli_check_exec_lines(ctest_t *test, deskimage_test_slice counter) {
    uint32_t exec_lines = 0;
    size_t cursor = 0;
    while (cursor < counter.len) {
        size_t end = cursor;
        while (end < counter.len && counter.ptr[end] != '\n') {
            end++;
        }
        size_t length = end - cursor;
        if (length >= 4u && memcmp(counter.ptr + cursor, "Exec", 4u) == 0) {
            exec_lines++;
            CHECK(test, deskimage_cli_exec_line_ok(counter.ptr + cursor, length));
        }
        cursor = end + 1u;
    }
    CHECK_EQ_U64(test, exec_lines, 1);
}

static void deskimage_cli_t_counter_exec_lines_have_no_quoting_and_no_old_pipeline(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *arguments[3] = {"deskimage", "--resolver", "192.0.2.1"};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(3, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    deskimage_cli_check_exec_lines(test, counter);
    CHECK(test, deskimage_test_copy_slice(counter, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK(test, !deskimage_assert_contains(state->scratch_a, "/bin/sh -c"));
    CHECK(test, !deskimage_assert_contains(state->scratch_a, "nft -j"));
    CHECK(test, !deskimage_assert_contains(state->scratch_a, "jq"));
}

static void deskimage_cli_t_counter_section_exists_for_zero_and_two_playbooks(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    char *zero_arguments[3] = {"deskimage", "--resolver", "192.0.2.1"};
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK_EQ_I64(test, deskimage_test_cli(3, zero_arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(counter, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_counter(test, state->scratch_a);
    CHECK_EQ_I64(test, deskimage_cli_run_pair(state, path_a, path_b), 0);
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(counter, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_counter(test, state->scratch_b);
    CHECK_EQ_STR(test, state->scratch_a, state->scratch_b);
}

static void deskimage_cli_t_counter_section_is_byte_identical_for_same_input(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK_EQ_I64(test, deskimage_cli_run_single(path_a), 0);
    CHECK(test, deskimage_test_copy_slice((deskimage_test_slice){state->out_sink.data,
                                    state->out_sink.length}, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice first_counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &first_counter));
    CHECK(test, deskimage_test_copy_slice(first_counter, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK_EQ_I64(test, deskimage_cli_run_single(path_a), 0);
    CHECK_EQ_MEM(test, state->out_sink.data, state->out_sink.length, state->scratch_a,
                 strlen(state->scratch_a));
    deskimage_test_slice second_counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &second_counter));
    CHECK_EQ_MEM(test, second_counter.ptr, second_counter.len, state->scratch_b, strlen(state->scratch_b));
}

static void deskimage_cli_t_counter_section_contains_no_host_name(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK_EQ_I64(test, deskimage_cli_run_pair(state, path_a, path_b), 0);
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    CHECK(test, !deskimage_assert_contains(counter.ptr, "site-a.example"));
    CHECK(test, !deskimage_assert_contains(counter.ptr, "site-b.example"));
    CHECK(test, !deskimage_assert_contains(counter.ptr, "media.site-a.example"));
}

static void deskimage_cli_t_input_order_does_not_change_output(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK_EQ_I64(test, deskimage_cli_run_pair(state, path_a, path_b), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    size_t first_length = state->out_sink.length;
    CHECK(test, deskimage_test_copy_slice((deskimage_test_slice){state->out_sink.data, first_length},
                                          state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK_EQ_I64(test, deskimage_cli_run_pair(state, path_b, path_a), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_MEM(test, state->out_sink.data, state->out_sink.length, state->scratch_a, first_length);
}

static void deskimage_cli_t_duplicates_across_and_within_playbooks_appear_once(ctest_t *test) {
    static const char *const dup_hosts[] = {
        "site-a.example", "site-a.example", "media.site-a.example"
    };
    deskimage_test_state *state = deskimage_test_state_get();
    char *path_a = NULL;
    char *path_b = NULL;
    deskimage_test_reset();
    CHECK(test, deskimage_cli_write_fixtures(state, &path_a, &path_b));
    CHECK(test, deskimage_test_make_playbook(state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES, dup_hosts, 3u));
    CHECK(test, deskimage_test_write_bytes(2u, "dup.playbook", state->scratch_a, strlen(state->scratch_a)));
    char *path_dup = deskimage_test_path(state, 2u, "dup.playbook");
    char *arguments[6] = {"deskimage", "--resolver", "192.0.2.1", path_a, path_b, path_dup};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(6, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK_EQ_U64(test, deskimage_assert_count(state->out_sink.data, "server=/media.site-a.example/"), 1);
    CHECK_EQ_U64(test, deskimage_assert_count(state->out_sink.data, "nftset=/media.site-a.example/"), 1);
    CHECK_EQ_U64(test, deskimage_assert_count(state->out_sink.data, "server=/site-a.example/"), 1);
    CHECK_EQ_U64(test, deskimage_assert_count(state->out_sink.data, "nftset=/site-a.example/"), 1);
}

static void deskimage_cli_check_no_hosts_sections(ctest_t *test, deskimage_test_state *state) {
    deskimage_assert_hosts no_hosts = {NULL, 0u};
    deskimage_test_slice nft;
    deskimage_test_slice dns;
    deskimage_test_slice counter;
    CHECK(test, deskimage_cli_split_output(state, &nft, &dns, &counter));
    CHECK(test, deskimage_test_copy_slice(nft, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES));
    CHECK(test, deskimage_test_copy_slice(dns, state->scratch_b, DESKIMAGE_TEST_SCRATCH_BYTES));
    deskimage_assert_nftables(test, state->scratch_a, "192.0.2.1");
    deskimage_assert_dnsmasq(test, state->scratch_b, &no_hosts, "192.0.2.53");
}

static void deskimage_cli_check_direct_no_hosts(ctest_t *test, deskimage_test_state *state) {
    deskimage_assert_hosts no_hosts = {NULL, 0u};
    CHECK(test, deskimage_parse_address(&state->work, "resolver", core_str_from_cstr("192.0.2.1"),
                                        &state->work.resolver));
    CHECK(test, deskimage_parse_address(&state->work, "upstream", core_str_from_cstr("192.0.2.53"),
                                        &state->work.upstream));
    core_buf_t direct;
    (void)core_buf_init(&direct, state->scratch_a, DESKIMAGE_TEST_SCRATCH_BYTES);
    deskimage_render_config config = {"deskguest0", &state->work.resolver, &state->work.upstream,
                                      &state->work.hosts};
    CHECK(test, deskimage_render_dnsmasq(&direct, &config));
    deskimage_assert_dnsmasq(test, core_buf_cstr(&direct), &no_hosts, "192.0.2.53");
}

static void deskimage_cli_t_no_hosts_opens_nothing(ctest_t *test) {
    deskimage_test_state *state = deskimage_test_state_get();
    char *arguments[3] = {"deskimage", "--resolver", "192.0.2.1"};
    deskimage_test_reset();
    CHECK_EQ_I64(test, deskimage_test_cli(3, arguments), 0);
    CHECK_EQ_STR(test, state->err_sink.data, "");
    CHECK(test, !deskimage_assert_contains(state->out_sink.data, "server=/"));
    CHECK(test, !deskimage_assert_contains(state->out_sink.data, "nftset=/"));
    CHECK(test, deskimage_assert_contains(state->out_sink.data, "counter name refused_count drop"));
    CHECK(test, deskimage_assert_contains(state->out_sink.data,
                                          "ip daddr @private_ipv4 counter name refused_count drop"));
    CHECK(test, deskimage_assert_contains(state->out_sink.data,
                                          "oifname \"deskguest0\" counter name refused_count drop"));
    deskimage_cli_check_no_hosts_sections(test, state);
    deskimage_cli_check_direct_no_hosts(test, state);
}

CTEST_SUITE("deskimage_cli",
            {"test_two_playbooks_match_expected_output_and_structure",
             deskimage_cli_t_two_playbooks_match_expected_output_and_structure},
            {"test_counter_script_writes_refused_file_from_text_output",
             deskimage_cli_t_counter_script_writes_refused_file_from_text_output},
            {"test_counter_script_refuses_missing_or_nondigit_line",
             deskimage_cli_t_counter_script_refuses_missing_or_nondigit_line},
            {"test_counter_exec_lines_have_no_quoting_and_no_old_pipeline",
             deskimage_cli_t_counter_exec_lines_have_no_quoting_and_no_old_pipeline},
            {"test_counter_section_exists_for_zero_and_two_playbooks",
             deskimage_cli_t_counter_section_exists_for_zero_and_two_playbooks},
            {"test_counter_section_is_byte_identical_for_same_input",
             deskimage_cli_t_counter_section_is_byte_identical_for_same_input},
            {"test_counter_section_contains_no_host_name",
             deskimage_cli_t_counter_section_contains_no_host_name},
            {"test_input_order_does_not_change_output",
             deskimage_cli_t_input_order_does_not_change_output},
            {"test_duplicates_across_and_within_playbooks_appear_once",
             deskimage_cli_t_duplicates_across_and_within_playbooks_appear_once},
            {"test_no_hosts_opens_nothing", deskimage_cli_t_no_hosts_opens_nothing})
