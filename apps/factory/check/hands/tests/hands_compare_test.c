#include <stdio.h>
#include <string.h>

#include "apps/factory/check/hands/tests/hands_kit.h"
#include "ctest/ctest.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);

static hands_list old_list;
static hands_list new_list;
static hands_compare_work cmp_work;
static char out_text[HANDS_KIT_TEXT_BUF];
static char ser_text[HANDS_KIT_TEXT_BUF];

static uint32_t run_cmp(ctest_t *test, size_t *out_len) {
    FILE *file = fmemopen(NULL, sizeof out_text, "w+");
    uint32_t diffs;
    CHECK(test, file != NULL);
    diffs = hands_compare(&old_list, &new_list, &cmp_work, file);
    CHECK(test, hands_kit_read_stream(file, out_text, sizeof out_text, out_len));
    CHECK(test, fclose(file) == 0);
    return diffs;
}

static bool add_one(hands_list *list, hands_kit_sample sample) {
    return hands_kit_add_sample(list, &sample);
}

static bool add_second_arg(hands_list *list, uint32_t index, const char *arg) {
    if (!hands_pool_put(list, arg, strlen(arg), &list->blocks[index].args[1])) return false;
    list->blocks[index].arg_count = 2u;
    return true;
}

static void t_same_list_has_no_differences(ctest_t *test) {
    size_t len = 0u;
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    CHECK(test, add_one(&old_list, (hands_kit_sample){"docker", 10u, "{run}", "--network=none", "PATH", 0u, HANDS_OK}));
    CHECK(test, add_one(&new_list, (hands_kit_sample){"docker", 99u, "{run}", "--network=none", "PATH", 0u, HANDS_OK}));
    CHECK_EQ_U64(test, run_cmp(test, &len), 0u);
    CHECK_EQ_STR(test, out_text, "same 1, different 0, only in old 0, only in new 0, not compared 0\n");
}

static void t_planted_docker_argument_change_is_named(ctest_t *test) {
    size_t len = 0u;
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    CHECK(test, add_one(&old_list, (hands_kit_sample){"docker", 4711u, NULL, "--network=none", "PATH", 0u, HANDS_OK}));
    CHECK(test, add_one(&new_list, (hands_kit_sample){"docker", 4711u, NULL, "--network=bridge", "PATH", 0u, HANDS_OK}));
    CHECK_EQ_U64(test, run_cmp(test, &len), 1u);
    CHECK(test, hands_kit_contains(out_text, len,
                                   "program docker, argument 1: \"--network=none\" became \"--network=bridge\", "
                                   "first asked for by event 4711\n"));
    CHECK(test, hands_kit_contains(out_text, len, "different 1,"));
}

static bool build_arg_env_lists(void) {
    bool good = true;
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    good = good && add_one(&old_list, (hands_kit_sample){"addarg", 1u, "a", "one", "ENV_A", 0u, HANDS_OK});
    good = good && add_one(&new_list, (hands_kit_sample){"addarg", 1u, "a", "one", "ENV_A", 0u, HANDS_OK});
    good = good && add_second_arg(&new_list, 0u, "two");
    good = good && add_one(&old_list, (hands_kit_sample){"remarg", 2u, "b", "one", "ENV_A", 0u, HANDS_OK});
    good = good && add_second_arg(&old_list, 1u, "two");
    good = good && add_one(&new_list, (hands_kit_sample){"remarg", 2u, "b", "one", "ENV_A", 0u, HANDS_OK});
    good = good && add_one(&old_list, (hands_kit_sample){"envchg", 3u, "c", "x", "OLD_ENV", 0u, HANDS_OK});
    return good && add_one(&new_list, (hands_kit_sample){"envchg", 3u, "c", "x", "NEW_ENV", 0u, HANDS_OK});
}

static void t_arg_and_env_differences_are_reported(ctest_t *test) {
    size_t len = 0u;
    CHECK(test, build_arg_env_lists());
    CHECK_EQ_U64(test, run_cmp(test, &len), 3u);
    CHECK(test, hands_kit_contains(out_text, len, "program addarg, argument 2: added \"two\""));
    CHECK(test, hands_kit_contains(out_text, len, "program remarg, argument 2: removed \"two\""));
    CHECK(test, hands_kit_contains(out_text, len, "program envchg, environment 1: \"OLD_ENV\" became \"NEW_ENV\""));
}

static bool build_status_lists(void) {
    bool good = true;
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    good = good && add_one(&old_list, (hands_kit_sample){"refnow", 4u, "d", "x", NULL, 0u, HANDS_OK});
    good = good && add_one(&new_list, (hands_kit_sample){"refnow", 4u, "d", NULL, NULL, 0u, HANDS_UNKNOWN_PROGRAM});
    good = good && add_one(&old_list, (hands_kit_sample){"taknow", 5u, "e", NULL, NULL, 0u, HANDS_WRONG_COUNT});
    good = good && add_one(&new_list, (hands_kit_sample){"taknow", 5u, "e", "x", NULL, 0u, HANDS_OK});
    good = good && add_one(&old_list, (hands_kit_sample){"oldonly", 6u, "f", "x", NULL, 0u, HANDS_OK});
    good = good && add_one(&new_list, (hands_kit_sample){"newonly", 7u, "g", "x", NULL, 0u, HANDS_OK});
    good = good && add_one(&old_list, (hands_kit_sample){"credchg", 8u, "h", "x", NULL, 0u, HANDS_OK});
    return good && add_one(&new_list, (hands_kit_sample){"credchg", 8u, "h", "x", NULL, 1u, HANDS_OK});
}

static void t_status_and_presence_differences_are_reported(ctest_t *test) {
    size_t len = 0u;
    CHECK(test, build_status_lists());
    CHECK_EQ_U64(test, run_cmp(test, &len), 5u);
    CHECK(test, hands_kit_contains(out_text, len, "program refnow: refused now (unknown-program)"));
    CHECK(test, hands_kit_contains(out_text, len, "program taknow: taken now"));
    CHECK(test, hands_kit_contains(out_text, len, "program oldonly: only in old"));
    CHECK(test, hands_kit_contains(out_text, len, "program newonly: only in new"));
    CHECK(test, hands_kit_contains(out_text, len, "program credchg: credential no became yes"));
}

static void t_more_than_200_diffs_are_capped(ctest_t *test) {
    size_t len = 0u;
    char name[32];
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    for (uint32_t index = 0u; index < 205u; index++) {
        (void)snprintf(name, sizeof name, "prog-%u", index);
        CHECK(test, add_one(&old_list, (hands_kit_sample){name, index + 1u, NULL, "a", NULL, 0u, HANDS_OK}));
    }
    CHECK_EQ_U64(test, run_cmp(test, &len), 205u);
    CHECK(test, hands_kit_contains(out_text, len, "and 5 more\n"));
    CHECK(test, hands_kit_contains(out_text, len, "only in old 205,"));
}

static void t_unknown_program_pair_is_not_compared(ctest_t *test) {
    size_t len = 0u;
    hands_list_reset(&old_list);
    hands_list_reset(&new_list);
    CHECK(test, add_one(&old_list, (hands_kit_sample){"mystery", 12u, "v", NULL, NULL, 0u, HANDS_UNKNOWN_PROGRAM}));
    CHECK(test, add_one(&new_list, (hands_kit_sample){"mystery", 19u, "v", NULL, NULL, 0u, HANDS_UNKNOWN_PROGRAM}));
    CHECK_EQ_U64(test, run_cmp(test, &len), 1u);
    CHECK(test, hands_kit_contains(out_text, len, "program mystery (set least): not compared (unknown program)"));
    CHECK(test, hands_kit_contains(out_text, len, "same 0, different 0, only in old 0, only in new 0, not compared 1\n"));
}

static void t_limit_and_env_digest_differences_are_reported(ctest_t *test) {
    static const char old_doc[] =
        "factory-hands 1\n"
        "program docker set least seq 1 times 1 arguments 1 environment 2 credential no limits 100 200 10 0\n"
        " 1 --network=none\n"
        " e PATH digest 0123456789abcdef\n"
        " e CUSTOM value not compared\n"
        "end 1\n";
    static const char new_doc[] =
        "factory-hands 1\n"
        "program docker set least seq 1 times 1 arguments 1 environment 2 credential no limits 100 200 20 1\n"
        " 1 --network=none\n"
        " e PATH digest fedcba9876543210\n"
        " e CUSTOM value not compared\n"
        "end 1\n";
    size_t len = 0u;
    CHECK_EQ_I64(test, hands_read_list(old_doc, sizeof old_doc - 1u, &old_list), HANDS_READ_OK);
    CHECK_EQ_I64(test, hands_read_list(new_doc, sizeof new_doc - 1u, &new_list), HANDS_READ_OK);
    CHECK_EQ_U64(test, run_cmp(test, &len), 1u);
    CHECK(test, hands_kit_contains(out_text, len, "environment 1 digest: \"0123456789abcdef\" became \"fedcba9876543210\""));
    CHECK(test, hands_kit_contains(out_text, len, "limit nproc: 10 became 20"));
    CHECK(test, hands_kit_contains(out_text, len, "limit untrusted: 0 became 1"));
    CHECK(test, hands_kit_contains(out_text, len, "same 0, different 1,"));
}

static void t_reader_rejects_cut_empty_and_bad_lists(ctest_t *test) {
    static const char empty[] = "";
    static const char bad_head[] = "factory-hands 2\nend 0\n";
    static const char no_end[] = "factory-hands 1\nprogram p set least seq 1 times 1 refused unknown-program\n";
    static const char bad_count[] = "factory-hands 1\nend 1\n";
    static const char bad_hex[] =
        "factory-hands 1\nprogram p set least seq 1 times 1 arguments 1 environment 0 credential no limits 0 0 0 0\n"
        " 1 a\\x0ab\nend 1\n";
    static const char extra_hex[] =
        "factory-hands 1\nprogram p set least seq 1 times 1 arguments 1 environment 0 credential no limits 0 0 0 0\n"
        " 1 \\x41\nend 1\n";
    static const char good_esc[] =
        "factory-hands 1\n"
        "program p\\x20q set least seq 1 times 1 arguments 1 environment 2 credential yes limits 4 5 6 1\n"
        " 1 a\\x0Ab\\x5Cc\\x7Fd\\xFF\n"
        " e PATH digest 0123456789abcdef\n"
        " e SECRET value not compared\n"
        "end 1\n";
    size_t back_len = 0u;
    CHECK(test, hands_read_list(empty, sizeof empty - 1u, &old_list) != HANDS_READ_OK);
    CHECK(test, hands_read_list(bad_head, sizeof bad_head - 1u, &old_list) != HANDS_READ_OK);
    CHECK(test, hands_read_list(no_end, sizeof no_end - 1u, &old_list) == HANDS_READ_TRUNCATED);
    CHECK(test, hands_read_list(bad_count, sizeof bad_count - 1u, &old_list) != HANDS_READ_OK);
    CHECK(test, hands_read_list(bad_hex, sizeof bad_hex - 1u, &old_list) != HANDS_READ_OK);
    CHECK(test, hands_read_list(extra_hex, sizeof extra_hex - 1u, &old_list) != HANDS_READ_OK);
    CHECK_EQ_I64(test, hands_read_list(good_esc, sizeof good_esc - 1u, &old_list), HANDS_READ_OK);
    CHECK(test, hands_write_list(&old_list, ser_text, sizeof ser_text, &back_len));
    CHECK_EQ_MEM(test, ser_text, back_len, good_esc, sizeof good_esc - 1u);
}

typedef void (*hands_mutate_fn)(factory_programs_spec *spec, procd_program *row);

typedef struct hands_diff_case {
    const char *program;
    uint32_t base_set;
    bool row_only;
    hands_mutate_fn mutate;
} hands_diff_case;

static factory_programs cmp_old_progs;
static factory_programs cmp_new_progs;
static factory_programs_spec cmp_mut_spec;
static hands_filled cmp_filled;
static hands_kit_args cmp_wish_args;
static const char *const cmp_alt_env[] = {
    "LC_ALL=C", "PATH=/alt/bin", "GIT_CONFIG_NOSYSTEM=1", "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0"};
static const container_mount cmp_extra_mount[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/data/toolchains", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true}};

static void mut_env_file(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.env_file = "/data/env";
}

static void mut_memory(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.memory_bytes = 134217728u;
}

static void mut_cpus(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.cpu_millis = 2000u;
}

static void mut_pids(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.pids = 128u;
}

static void mut_mounts(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.mounts = cmp_extra_mount;
    spec->container.mount_count = 4u;
}

static void mut_second_docker(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->beside[0].docker = "/tools/docker-alt";
}

static void mut_clone_gate(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->clone.gate = "/data/gate-alt";
}

static void mut_disk_roots(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->disk.roots = "/data/extra-one:0:1";
}

static void mut_brief_repo(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->brief.repository = "other/repo";
}

static void mut_publish_bare(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->publish.bare = "/data/bare";
}

static void mut_issues_label(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->issues.label = "triage";
}

static void mut_pull_repo(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->pull.repository = "other/repo";
}

static void mut_row_nproc(factory_programs_spec *spec, procd_program *row) {
    (void)spec;
    row->nproc_limit = 32u;
}

static void mut_row_cpu(factory_programs_spec *spec, procd_program *row) {
    (void)spec;
    row->cpu_default_ms = 5000u;
}

static void mut_row_mem(factory_programs_spec *spec, procd_program *row) {
    (void)spec;
    row->mem_default_bytes = 268435456u;
}

static void mut_row_untrusted(factory_programs_spec *spec, procd_program *row) {
    (void)spec;
    row->untrusted = true;
}

static void mut_row_env_value(factory_programs_spec *spec, procd_program *row) {
    (void)spec;
    row->environment = cmp_alt_env;
    row->env_count = 5u;
}

static void mut_offline_off(factory_programs_spec *spec, procd_program *row) {
    (void)row;
    spec->container.offline = false;
    spec->container.mount_count = 4u;
}

static bool put_filled_vals(hands_list *list, hands_block *block) {
    for (uint32_t idx = 0u; idx < cmp_filled.val_count; idx++) {
        if (!hands_pool_put(list, cmp_filled.vals[idx], cmp_filled.val_lens[idx], &block->values[idx])) return false;
    }
    return true;
}

static bool put_filled_args(hands_list *list, hands_block *block) {
    for (uint32_t idx = 0u; idx < cmp_filled.arg_count; idx++) {
        if (!hands_pool_put(list, cmp_filled.argv[idx], strlen(cmp_filled.argv[idx]), &block->args[idx])) return false;
    }
    return true;
}

static bool put_one_filled_env(hands_list *list, hands_block *block, uint32_t idx) {
    char digest[HANDS_DIGEST_HEX];
    size_t pair_len = strlen(cmp_filled.envp[idx]);
    size_t name_len = 0u;
    if (!hands_env_name(cmp_filled.envp[idx], pair_len, &name_len)) return false;
    if (!hands_pool_put(list, cmp_filled.envp[idx], name_len, &block->envs[idx])) return false;
    if (!hands_env_digest(cmp_filled.envp[idx], pair_len, name_len, digest)) return true;
    return hands_pool_put(list, digest, HANDS_DIGEST_HEX, &block->env_digests[idx]);
}

static bool put_filled_envs(hands_list *list, hands_block *block) {
    for (uint32_t idx = 0u; idx < cmp_filled.env_count; idx++) {
        if (!put_one_filled_env(list, block, idx)) return false;
    }
    return true;
}

static void init_filled_block(hands_block *block) {
    memset(block, 0, sizeof *block);
    block->seq = 7u;
    block->times = 1u;
    block->mem_default_bytes = cmp_filled.mem_default_bytes;
    block->cpu_default_ms = cmp_filled.cpu_default_ms;
    block->nproc_limit = cmp_filled.nproc_limit;
    block->untrusted = cmp_filled.untrusted;
    block->val_count = cmp_filled.val_count;
    block->arg_count = cmp_filled.arg_count;
    block->env_count = cmp_filled.env_count;
}

static bool fill_block_from_row(hands_list *list, const procd_program *row, const char *set_name) {
    hands_block *block = &list->blocks[0];
    hands_wish wish;
    hands_kit_make_args(row, 42u, 0u, &cmp_wish_args);
    wish = (hands_wish){.program = row->name, .program_bytes = hands_u32_of(strlen(row->name)),
                        .arg_count = cmp_wish_args.count, .args_bytes = cmp_wish_args.used,
                        .args = cmp_wish_args.bytes, .work_root = hands_work_root(),
                        .run_id = 42u, .normalize_run = true};
    if (hands_fill_row(row, &wish, &cmp_filled) != HANDS_OK) return false;
    hands_list_reset(list);
    init_filled_block(block);
    if (!hands_pool_put(list, row->name, strlen(row->name), &block->program)) return false;
    if (!hands_pool_put(list, set_name, strlen(set_name), &block->set_name)) return false;
    if (!put_filled_vals(list, block) || !put_filled_args(list, block) || !put_filled_envs(list, block)) return false;
    block->key_hash = hands_block_hash(list, block);
    list->block_count = 1u;
    return true;
}

static procd_program *find_mut_program(factory_programs *progs, const char *name, size_t len) {
    for (uint32_t idx = 0u; idx < progs->row_count; idx++) {
        if (strlen(progs->rows[idx].name) == len && memcmp(progs->rows[idx].name, name, len) == 0) {
            return &progs->rows[idx];
        }
    }
    return NULL;
}

static bool prepare_diff_pair(const hands_diff_case *item, const procd_program **old_out, procd_program **new_out) {
    const factory_programs_spec *base = hands_base_spec(item->base_set);
    size_t prog_len = strlen(item->program);
    if (base == NULL || !factory_programs_build(&cmp_old_progs, base)) return false;
    *old_out = hands_find_program(cmp_old_progs.rows, cmp_old_progs.row_count, item->program, prog_len);
    cmp_mut_spec = *base;
    if (!item->row_only) item->mutate(&cmp_mut_spec, NULL);
    if (!factory_programs_build(&cmp_new_progs, &cmp_mut_spec)) return false;
    *new_out = find_mut_program(&cmp_new_progs, item->program, prog_len);
    if (*old_out == NULL || *new_out == NULL) return false;
    if (item->row_only) item->mutate(NULL, *new_out);
    return true;
}

static void check_diff_case(ctest_t *test, const hands_diff_case *item) {
    const char *set_name = item->base_set == 0u ? "least" : "all";
    const procd_program *old_row = NULL;
    procd_program *new_row = NULL;
    char needle[64];
    size_t out_len = 0u;
    CHECK(test, prepare_diff_pair(item, &old_row, &new_row));
    CHECK(test, fill_block_from_row(&old_list, old_row, set_name));
    CHECK(test, fill_block_from_row(&new_list, new_row, set_name));
    CHECK_EQ_U64(test, run_cmp(test, &out_len), 1u);
    (void)snprintf(needle, sizeof needle, "program %s", item->program);
    CHECK(test, hands_kit_contains(out_text, out_len, needle));
}

static void t_setting_and_row_differences_name_program(ctest_t *test) {
    static const hands_diff_case cases[] = {
        {"docker", 0u, false, mut_env_file},
        {"docker", 0u, false, mut_memory},
        {"docker", 0u, false, mut_cpus},
        {"docker", 0u, false, mut_pids},
        {"docker", 0u, false, mut_mounts},
        {"docker", 1u, false, mut_offline_off},
        {"docker-2", 0u, false, mut_second_docker},
        {"git-gate", 0u, false, mut_clone_gate},
        {"factory-disk-watch", 0u, false, mut_disk_roots},
        {"gh-issue", 0u, false, mut_brief_repo},
        {"git-push", 0u, false, mut_publish_bare},
        {"gh-issues", 0u, false, mut_issues_label},
        {"gh-pull", 0u, false, mut_pull_repo},
        {"docker", 0u, true, mut_row_nproc},
        {"docker", 0u, true, mut_row_cpu},
        {"docker", 0u, true, mut_row_mem},
        {"docker", 0u, true, mut_row_untrusted},
        {"git-head", 0u, true, mut_row_env_value}};
    for (uint32_t idx = 0u; idx < sizeof cases / sizeof cases[0]; idx++) {
        check_diff_case(test, &cases[idx]);
    }
}

CTEST_SUITE("hands_compare",
            {"same_list_has_no_differences", t_same_list_has_no_differences},
            {"planted_docker_argument_change_is_named", t_planted_docker_argument_change_is_named},
            {"arg_and_env_differences_are_reported", t_arg_and_env_differences_are_reported},
            {"status_and_presence_differences_are_reported", t_status_and_presence_differences_are_reported},
            {"more_than_200_diffs_are_capped", t_more_than_200_diffs_are_capped},
            {"unknown_program_pair_is_not_compared", t_unknown_program_pair_is_not_compared},
            {"limit_and_env_digest_differences_are_reported", t_limit_and_env_digest_differences_are_reported},
            {"reader_rejects_cut_empty_and_bad_lists", t_reader_rejects_cut_empty_and_bad_lists},
            {"setting_and_row_differences_name_program", t_setting_and_row_differences_name_program})
