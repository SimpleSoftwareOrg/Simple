#include <string.h>

#include "ctest/ctest.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

static postshadow_kit_lines cli_out;
static postshadow_kit_lines cli_err;

static unsigned char cli_exp_bytes[4096];

static postshadow_status postshadow_cli_run(const char *export_text, const postshadow_options *opts) {
    postshadow_run_args args;
    size_t length = strlen(export_text);
    postshadow_kit_lines_clear(&cli_out);
    postshadow_kit_lines_clear(&cli_err);
    if (length > 0) memcpy(cli_exp_bytes, export_text, length);
    args = (postshadow_run_args){
        .log_source = postshadow_kit_log_source(),
        .export_data = cli_exp_bytes,
        .export_size = length,
        .options = opts,
        .out_sink = postshadow_kit_lines_sink(&cli_out),
        .err_sink = postshadow_kit_lines_sink(&cli_err),
    };
    return postshadow_run_memory(&args, postshadow_kit_work());
}

static void postshadow_cli_counts_only_hides_text_and_ids(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 4, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "SecretDraftPhrase",
                                  .images = {"poster-secret"}, .image_count = 1};
    const char *exp = "telegram\t20000000000000000000000000000004\t2027-01-15T08:00:00Z\ten\t"
                      "SecretPublishedPhrase https://example.invalid/x\tposter-other\n";
    postshadow_default_options(&opts);
    opts.counts_only = true;
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, cli_out.count, 3);
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "SecretDraftPhrase"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "SecretPublishedPhrase"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "20000000000000000000000000000004"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "example.invalid"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "poster-secret"));
}

static void postshadow_cli_default_hides_text_show_text_adds_lines(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 5, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "AlphaOne\nBetaDraft",
                                  .schedule = true, .due_utc = 1800000000};
    const char *exp = "telegram\t20000000000000000000000000000005\t2027-01-15T08:00:00Z\ten\t"
                      "AlphaOne\\nBetaLive\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&cli_out, "text_offset=13"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "BetaDraft"));
    CHECK(test, !postshadow_kit_lines_contain(&cli_out, "BetaLive"));
    opts.show_text = true;
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK(test, postshadow_kit_lines_contain(&cli_out, "  draft: BetaDraft"));
    CHECK(test, postshadow_kit_lines_contain(&cli_out, "  published: BetaLive"));
}

static void postshadow_cli_log_is_never_modified(ctest_t *test) {
    postshadow_options opts;
    size_t bytes_before = 0;
    size_t bytes_after = 0;
    uint32_t crc_before;
    uint64_t fsyncs_before;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_finish_log());
    crc_before = postshadow_kit_fs_crc(&bytes_before);
    fsyncs_before = postshadow_kit_fs_fsyncs();
    CHECK_EQ_I64(test, postshadow_cli_run("", &opts), POSTSHADOW_OK);
    CHECK_EQ_U64(test, postshadow_kit_fs_fsyncs(), fsyncs_before);
    CHECK_EQ_U64(test, postshadow_kit_fs_crc(&bytes_after), crc_before);
    CHECK_EQ_U64(test, bytes_after, bytes_before);
}

static void postshadow_cli_bad_export_and_missing_log(ctest_t *test) {
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open());
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run("badline\n", &opts), POSTSHADOW_ERR_EXPORT);
    CHECK(test, postshadow_kit_lines_contain(&cli_err, "line 1:"));
    CHECK(test, postshadow_kit_open_empty_fs());
    CHECK_EQ_I64(test, postshadow_cli_run("", &opts), POSTSHADOW_ERR_LOG);
    CHECK(test, postshadow_kit_lines_contain(&cli_err, "failed to replay event log"));
}

static void postshadow_cli_arg_parsing_flags_and_errors(ctest_t *test) {
    postshadow_cli_args parsed;
    char *good[] = {"postshadow", "--tolerance", "120", "--show-text", "--no-ignore-crlf",
                    "--no-ignore-trailing-space", "--no-ignore-trailing-empty", "log.raw", "exp.tsv"};
    char *conflict[] = {"postshadow", "--show-text", "--counts-only", "log.raw", "exp.tsv"};
    char *bad_tol[] = {"postshadow", "--tolerance", "-5", "log.raw", "exp.tsv"};
    char *missing[] = {"postshadow", "log.raw"};
    postshadow_kit_lines_clear(&cli_err);
    CHECK(test, postshadow_parse_args(9, good, &parsed, postshadow_kit_lines_sink(&cli_err)));
    CHECK_EQ_U64(test, parsed.options.tolerance_s, 120);
    CHECK(test, parsed.options.show_text);
    CHECK(test, !parsed.options.text.ignore_crlf);
    CHECK(test, !parsed.options.text.ignore_trailing_space);
    CHECK(test, !parsed.options.text.ignore_trailing_empty);
    CHECK(test, !postshadow_parse_args(5, conflict, &parsed, postshadow_kit_lines_sink(&cli_err)));
    CHECK(test, !postshadow_parse_args(5, bad_tol, &parsed, postshadow_kit_lines_sink(&cli_err)));
    CHECK(test, !postshadow_parse_args(2, missing, &parsed, postshadow_kit_lines_sink(&cli_err)));
}

CTEST_SUITE("postshadow_cli",
            {"counts_only_hides_text_and_ids", postshadow_cli_counts_only_hides_text_and_ids},
            {"default_hides_text_show_text_adds_lines", postshadow_cli_default_hides_text_show_text_adds_lines},
            {"log_is_never_modified", postshadow_cli_log_is_never_modified},
            {"bad_export_and_missing_log", postshadow_cli_bad_export_and_missing_log},
            {"arg_parsing_flags_and_errors", postshadow_cli_arg_parsing_flags_and_errors})
