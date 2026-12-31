#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/nastyserve/tests/nastyserve_toy.h"

enum { ORDERS = 60, SHARE = 60000, FILE_BYTES = 4194304, OTHER_SEED = 8 };

static const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = ORDERS};
static unsigned char first_file[FILE_BYTES];
static unsigned char second_file[FILE_BYTES];
static nastyserve_order first_log[NASTYSERVE_LOG];

static nastyserve_config shared_config(uint64_t seed) {
    nastyserve_config config = nastykit_config(NULL, 0);
    config.seed = seed;
    for (nastyserve_kind kind = NASTYSERVE_LATE; kind < NASTYSERVE_MESSAGE_LATE; kind++) config.share_ppm[kind] = SHARE;
    return config;
}

static size_t run(nastyserve_config *config, unsigned char *into) {
    ports_kfs_t files;
    size_t got = 0;
    if (!nastytoy_open(&plan, config) || !nastytoy_run() || hostsim_stop(&nastytoy_sim) != ROOT_EXIT_OK) return 0;
    files = hostsim_files(&nastytoy_sim, HOSTSIM_PLACE_DATA);
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.raw"), (ports_room_t){into, FILE_BYTES}, &got) != PORTS_KFS_OK) return 0;
    return got;
}

static uint32_t keep_log(void) {
    memcpy(first_log, nastykit_nasty.log, sizeof first_log);
    return nastykit_nasty.counts.spoiled & UINT32_MAX;
}

static bool same_order(const nastyserve_order *left, const nastyserve_order *right) {
    if (left == NULL || right == NULL || strcmp(left->host, right->host) != 0) return false;
    return left->kind == right->kind && left->number == right->number && left->value == right->value;
}

static void t_r2_one_seed_gives_the_same_misbehaviour(ctest_t *test) {
    nastyserve_config config = shared_config(7);
    size_t first = run(&config, first_file);
    uint32_t spoiled = keep_log();
    size_t second = run(&config, second_file);
    CHECK(test, first > 0 && spoiled > ORDERS / 2);
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, spoiled);
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
    for (uint32_t index = 0; index < spoiled; index++) {
        CHECK(test, same_order(&first_log[index], nastyserve_log_at(&nastykit_nasty, index)));
    }
}

static void t_another_seed_gives_another_misbehaviour(ctest_t *test) {
    nastyserve_config config = shared_config(7);
    uint32_t same = 0;
    uint32_t spoiled;
    CHECK(test, run(&config, first_file) > 0);
    spoiled = keep_log();
    config = shared_config(OTHER_SEED);
    CHECK(test, run(&config, second_file) > 0);
    for (uint32_t index = 0; index < spoiled; index++) {
        if (same_order(&first_log[index], nastyserve_log_at(&nastykit_nasty, index))) same++;
    }
    CHECK(test, same < spoiled / 4);
}

static void t_the_log_of_a_seed_given_as_orders_is_the_same_run(ctest_t *test) {
    nastyserve_config config = shared_config(7);
    size_t first = run(&config, first_file);
    size_t second;
    config = nastykit_config(first_log, keep_log());
    config.seed = OTHER_SEED;
    second = run(&config, second_file);
    CHECK(test, first > 0);
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
}

static void t_removing_one_order_does_not_move_the_others(ctest_t *test) {
    static const nastyserve_order orders[] = {{.host = NASTYKIT_SHOP, .kind = NASTYSERVE_FOREIGN_LETTERS, .number = 3},
                                       {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_CUT, .number = 7},
                                       {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LATE, .number = 8},
                                       {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_OTHER_TYPE, .number = 20}};
    nastyserve_config config = nastykit_config(orders, 4);
    nastytoy_answer answer;
    static char kept[256];
    size_t kept_len;
    CHECK(test, run(&config, first_file) > 0);
    CHECK_EQ_U64(test, keep_log(), 4);
    CHECK(test, nastytoy_told(20, &answer));
    kept_len = answer.body.len;
    CHECK(test, kept_len < sizeof kept);
    if (kept_len < sizeof kept) memcpy(kept, answer.body.ptr, kept_len);
    config = nastykit_config(orders + 1, 3);
    CHECK(test, run(&config, second_file) > 0);
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, 3);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, same_order(&first_log[index + 1u], nastyserve_log_at(&nastykit_nasty, index)));
    }
    CHECK(test, nastytoy_told(20, &answer));
    CHECK_EQ_MEM(test, answer.body.ptr, answer.body.len, kept, kept_len);
}

CTEST_SUITE("nastyserve_seed",
            {"r2_one_seed_gives_the_same_misbehaviour", t_r2_one_seed_gives_the_same_misbehaviour},
            {"another_seed_gives_another_misbehaviour", t_another_seed_gives_another_misbehaviour},
            {"the_log_of_a_seed_given_as_orders_is_the_same_run", t_the_log_of_a_seed_given_as_orders_is_the_same_run},
            {"removing_one_order_does_not_move_the_others", t_removing_one_order_does_not_move_the_others})
