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
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, cli_out.count, 4);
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
    CHECK(test, postshadow_kit_open_in_zone());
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
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_finish_log());
    crc_before = postshadow_kit_fs_crc(&bytes_before);
    fsyncs_before = postshadow_kit_fs_fsyncs();
    CHECK_EQ_I64(test, postshadow_cli_run("", &opts), POSTSHADOW_NOTHING);
    CHECK_EQ_U64(test, postshadow_kit_fs_fsyncs(), fsyncs_before);
    CHECK_EQ_U64(test, postshadow_kit_fs_crc(&bytes_after), crc_before);
    CHECK_EQ_U64(test, bytes_after, bytes_before);
}

static void postshadow_cli_bad_export_and_missing_log(ctest_t *test) {
    postshadow_options opts;
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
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

static uint32_t postshadow_cli_system_scratch(const ev_system *sys) {
    uint32_t largest = 0;
    for (uint16_t sub_idx = 0; sub_idx < sys->subsystem_count; sub_idx++) {
        const ev_subsystem *sub = &sys->subsystems[sub_idx];
        for (uint16_t inst_idx = 0; inst_idx < sub->instance_count; inst_idx++) {
            uint32_t need = sub->instances[inst_idx].module->scratch_bytes;
            if (need > largest) largest = need;
        }
    }
    return largest;
}

static uint32_t postshadow_cli_largest_scratch(const ev_application *app) {
    uint32_t largest = 0;
    for (uint16_t sys_idx = 0; sys_idx < app->system_count; sys_idx++) {
        uint32_t need = postshadow_cli_system_scratch(app->systems[sys_idx]);
        if (need > largest) largest = need;
    }
    return largest;
}

static void postshadow_cli_pin_bounds(ctest_t *test, const evplan_counts *need, size_t replay_need,
                                      uint32_t largest_scratch) {
    CHECK(test, replay_need > 0);
    CHECK(test, POSTSHADOW_WINDOW_BYTES >= RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, POSTSHADOW_SYSTEM_COUNT, 4);
    CHECK_EQ_U64(test, POSTSHADOW_GROUP_BYTES, 4194304);
    CHECK_EQ_U64(test, POSTSHADOW_WINDOW_BYTES, 131072);
    CHECK_EQ_U64(test, POSTSHADOW_SLOT_BYTES, 4194344);
    CHECK_EQ_U64(test, POSTSHADOW_REPLAY_BYTES, 9044048);
    CHECK_EQ_U64(test, POSTSHADOW_SCRATCH_BYTES, 524288);
    CHECK_EQ_U64(test, POSTSHADOW_KINDS_CAP, 512);
    CHECK_EQ_U64(test, POSTSHADOW_REFS_CAP, 1024);
    CHECK_EQ_U64(test, POSTSHADOW_INSTANCES_CAP, 64);
    CHECK_EQ_U64(test, need->kinds, 283);
    CHECK_EQ_U64(test, replay_need, 9044048);
    CHECK_EQ_U64(test, largest_scratch, 357984);
}

static void postshadow_cli_system_bounds_hold(ctest_t *test) {
    const ev_application *app = postshadow_application();
    evplan_counts need;
    evreplay_config cfg;
    size_t replay_need;
    uint32_t largest_scratch = postshadow_cli_largest_scratch(app);
    memset(&cfg, 0, sizeof cfg);
    cfg.application = app;
    cfg.group_bytes = POSTSHADOW_GROUP_BYTES;
    cfg.window_bytes = POSTSHADOW_WINDOW_BYTES;
    replay_need = evreplay_memory_bytes(&cfg);
    CHECK(test, evplan_need(app, &need));
    CHECK(test, app->system_count <= POSTSHADOW_SYSTEM_COUNT);
    CHECK(test, need.kinds <= POSTSHADOW_KINDS_CAP);
    CHECK(test, need.refs <= POSTSHADOW_REFS_CAP);
    CHECK(test, need.instances <= POSTSHADOW_INSTANCES_CAP);
    CHECK(test, POSTING_STEP_BYTES <= POSTSHADOW_GROUP_BYTES);
    CHECK(test, replay_need <= POSTSHADOW_REPLAY_BYTES);
    CHECK(test, largest_scratch <= POSTSHADOW_SCRATCH_BYTES);
    postshadow_cli_pin_bounds(test, &need, replay_need, largest_scratch);
}

static void postshadow_cli_replays_one_system_log_without_calendar_facts(ctest_t *test) {
    postshadow_options opts;
    postshadow_kit_draft draft = {.event_tag = 6, .channel = 1, .lang = {'e', 'n'},
                                  .event_start_utc = 1800000000, .text = "Plain draft"};
    const posting_zone_setting zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    const char *exp = "telegram\t20000000000000000000000000000006\t2027-01-15T08:00:00Z\ten\tPlain draft\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_posting_only());
    CHECK(test, postshadow_kit_set_zone(&zone));
    CHECK(test, postshadow_kit_add_draft(&draft));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.missing, 0);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].diff_mask, POSTSHADOW_DIFF_NOT_PLANNED);
}

static void postshadow_cli_replays_routed_calendar_fact(ctest_t *test) {
    postshadow_options opts;
    const char lang[EDITORIAL_LANG_BYTES] = {'e', 'n'};
    const char *exp = "telegram\t20000000000000000000000000000007\t2027-01-20T08:00:00Z\ten\tCalendar show\t\n";
    postshadow_default_options(&opts);
    CHECK(test, postshadow_kit_open_in_zone());
    CHECK(test, postshadow_kit_add_routed_calendar_draft(7u, 1u, lang, "Calendar show"));
    CHECK(test, postshadow_kit_finish_log());
    CHECK_EQ_I64(test, postshadow_cli_run(exp, &opts), POSTSHADOW_DIFF);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.total.missing, 0);
    CHECK_EQ_U64(test, postshadow_kit_work()->report.pairs[0].diff_mask, POSTSHADOW_DIFF_NOT_PLANNED);
}

CTEST_SUITE("postshadow_cli",
            {"counts_only_hides_text_and_ids", postshadow_cli_counts_only_hides_text_and_ids},
            {"default_hides_text_show_text_adds_lines", postshadow_cli_default_hides_text_show_text_adds_lines},
            {"log_is_never_modified", postshadow_cli_log_is_never_modified},
            {"bad_export_and_missing_log", postshadow_cli_bad_export_and_missing_log},
            {"arg_parsing_flags_and_errors", postshadow_cli_arg_parsing_flags_and_errors},
            {"system_bounds_hold", postshadow_cli_system_bounds_hold},
            {"replays_one_system_log_without_calendar_facts",
             postshadow_cli_replays_one_system_log_without_calendar_facts},
            {"replays_routed_calendar_fact", postshadow_cli_replays_routed_calendar_fact})
