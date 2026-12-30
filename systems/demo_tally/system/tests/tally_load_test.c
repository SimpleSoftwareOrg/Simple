#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_dl/posix_dl.h"
#include "lib/io/posix_dl/tests/dl_kit.h"
#include "lib/rt/evgraft/evgraft.h"
#include "systems/demo_tally/system/tally_so_bytes.h"
#include "systems/demo_tally/system/tally_system.h"
#include "systems/demo_tally/system/tests/file_bench.h"

enum { LOAD_TABLE_BYTES = 16384, LOAD_STATE_BYTES = 1024, LOAD_NUMBERS = offsetof(evgraft_export, system) / sizeof(uint32_t) };

static _Alignas(8) unsigned char table_memory[LOAD_TABLE_BYTES];
static _Alignas(8) unsigned char state_memory[LOAD_STATE_BYTES];
static file_plan linked_plan;
static file_plan loaded_plan;
static pdl_file loaded;

static const uint32_t expected[LOAD_NUMBERS] = {
    EVGRAFT_CONTRACT, EVGRAFT_HEAD_BYTES, EVGRAFT_ENTRY_BYTES, EVGRAFT_FIELD_BYTES, EVGRAFT_CATALOG_BYTES, EVGRAFT_HANDLER_BYTES,
    EVGRAFT_EMIT_BYTES, EVGRAFT_FOLD_BYTES, EVGRAFT_READ_BYTES, EVGRAFT_SELECTOR_BYTES, EVGRAFT_MODULE_BYTES, EVGRAFT_BIND_BYTES,
    EVGRAFT_INSTANCE_BYTES, EVGRAFT_SUBSYSTEM_BYTES, EVGRAFT_KIND_REF_BYTES, EVGRAFT_SYSTEM_BYTES,
    EVGRAFT_OUT_BYTES, EVGRAFT_VIEW_BYTES};

static pdl_result opened(const uint8_t *digest) {
    int32_t source = dl_kit_file((dl_kit_part){.bytes = tally_so_bytes, .size = tally_so_bytes_len});
    pdl_order order = {.source = source, .digest = digest, .symbol = "simple_system", .numbers = expected, .number_count = LOAD_NUMBERS};
    pdl_result result = pdl_open(&loaded, &order);
    dl_kit_shut(source);
    return result;
}

static void check_works_like_the_linked_one(ctest_t *test, const evgraft_export *exported) {
    static const ev_system *const apps[] = {&tally_system};
    static _Alignas(8) unsigned char linked_bytes[FILE_AREA_BYTES];
    static _Alignas(8) unsigned char loaded_bytes[FILE_AREA_BYTES];
    static evgraft_report report;
    static ev_system grafted;
    evgraft_args args = {.foreign = exported->system, .apps = apps, .app_count = 1, .table_mem = table_memory,
                         .table_bytes = sizeof table_memory, .state_mem = state_memory, .state_bytes = sizeof state_memory};
    CHECK_EQ_U64(test, evgraft_graft(&grafted, &args, &report), EVGRAFT_OK);
    CHECK(test, file_bench_plan(&linked_plan, &tally_system) && file_bench_plan(&loaded_plan, &grafted));
    uint32_t used = file_bench_add_five(&linked_plan.plan, linked_bytes);
    CHECK(test, used > 0);
    CHECK_EQ_U64(test, file_bench_add_five(&loaded_plan.plan, loaded_bytes), used);
    CHECK_EQ_MEM(test, linked_bytes, sizeof linked_bytes, loaded_bytes, sizeof loaded_bytes);
}

static void t_the_system_from_its_file_works_like_the_linked_one(ctest_t *test) {
    uint8_t digest[PDL_DIGEST_BYTES];
    evgraft_report report;
    CHECK(test, sha256_of(tally_so_bytes, tally_so_bytes_len, digest));
    CHECK_EQ_U64(test, opened(digest), PDL_OK);
    const evgraft_export *exported = loaded.exported;
    if (exported == NULL) return;
    CHECK_EQ_U64(test, evgraft_check_export(exported, &report), EVGRAFT_OK);
    check_works_like_the_linked_one(test, exported);
    CHECK_EQ_U64(test, pdl_close(&loaded), PDL_OK);
}

static void t_another_digest_is_refused(ctest_t *test) {
    uint8_t digest[PDL_DIGEST_BYTES];
    CHECK(test, sha256_of(tally_so_bytes, tally_so_bytes_len, digest));
    digest[0] ^= 1u;
    CHECK_EQ_U64(test, opened(digest), PDL_DIGEST);
    CHECK(test, loaded.exported == NULL);
}

CTEST_SUITE("tally_load",
            {"the_system_from_its_file_works_like_the_linked_one", t_the_system_from_its_file_works_like_the_linked_one},
            {"another_digest_is_refused", t_another_digest_is_refused})
