#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/root/desk_root_fixture_rgb_1x1.h"
#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/drv/framecheck/framecheck.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct desk_framecheck_seen {
    uint32_t count;
    uint32_t other;
    framecheck_done rows[4];
} desk_framecheck_seen;

static desk_root_kit desk_framecheck_kit;
static unsigned char desk_framecheck_test_frame_hash[FRAMECHECK_HASH_BYTES];

static void desk_framecheck_test_hex(const unsigned char hash[FRAMECHECK_HASH_BYTES], char out[65]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0u; index < 32u; index++) {
        out[index * 2u] = digits[(hash[index] >> 4u) & 0x0Fu];
        out[index * 2u + 1u] = digits[hash[index] & 0x0Fu];
    }
    out[64] = '\0';
}

static bool desk_framecheck_test_store(const unsigned char *bytes, size_t length,
                                       unsigned char out_hash[FRAMECHECK_HASH_BYTES]) {
    ports_kfs_t files = simfs_port(&desk_framecheck_kit.blob_fs);
    char name[65];
    if (files.ops == NULL || !sha256_of(bytes, length, out_hash)) return false;
    desk_framecheck_test_hex(out_hash, name);
    return files.ops->replace(files.ctx, (core_str_t){name, 64u}, (ports_bytes_t){bytes, length}, 0600u) == PORTS_KFS_OK;
}

static bool desk_framecheck_test_start(void) {
    desk_kit_reset(&desk_framecheck_kit, 1800000000);
    if (!desk_kit_start(&desk_framecheck_kit)) return false;
    return desk_framecheck_test_store(desk_root_fixture_rgb_1x1, desk_root_fixture_rgb_1x1_len,
                                      desk_framecheck_test_frame_hash);
}

static void desk_framecheck_test_wanted(framecheck_wanted *wanted, uint64_t request_num,
                                        const unsigned char *frame_hash,
                                        const unsigned char *ref_hash) {
    memset(wanted, 0, sizeof *wanted);
    wanted->request_num = request_num;
    memcpy(wanted->frame_hash, frame_hash, FRAMECHECK_HASH_BYTES);
    memcpy(wanted->ref_hash, ref_hash, FRAMECHECK_HASH_BYTES);
    wanted->left = 0u;
    wanted->top = 0u;
    wanted->width = 1u;
    wanted->height = 1u;
    wanted->kind = FRAMECHECK_KIND_HASH;
    wanted->tol_pct = 0u;
    wanted->delta = 0u;
}

static bool desk_framecheck_test_push(const framecheck_wanted *wanted) {
    desk_app_rc pushed = desk_app_push_input(&desk_framecheck_kit.app, WORK_FRAMECHECK_WANTED,
                                             wanted, sizeof *wanted);
    if (pushed != DESK_APP_OK) return false;
    return desk_kit_run_turns(&desk_framecheck_kit, 8u, 100u);
}

static bool desk_framecheck_test_visit(void *context, const rawfile_record *record) {
    desk_framecheck_seen *seen = context;
    framecheck_done done;
    if (seen == NULL || record == NULL) return false;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_FRAMECHECK_DONE) return true;
    if (record->head.len != FRAMECHECK_DONE_BYTES || seen->count >= 4u) {
        seen->other++;
        return true;
    }
    memcpy(&done, record->payload, sizeof done);
    seen->rows[seen->count] = done;
    seen->count++;
    return true;
}

static void desk_framecheck_test_scan(ctest_t *test, desk_framecheck_seen *seen) {
    memset(seen, 0, sizeof *seen);
    CHECK_EQ_I64(test, evhost_scan(&desk_framecheck_kit.app.host, desk_framecheck_test_visit, seen),
                 EVHOST_OK);
}

static void t_desk_framecheck_hash_match_stores_one_done(ctest_t *test) {
    static const unsigned char pixel[3] = {0x12u, 0x34u, 0x56u};
    unsigned char pixel_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    desk_framecheck_seen seen;
    CHECK(test, desk_framecheck_test_start());
    CHECK(test, sha256_of(pixel, sizeof pixel, pixel_hash));
    desk_framecheck_test_wanted(&wanted, 41u, desk_framecheck_test_frame_hash, pixel_hash);
    CHECK(test, desk_framecheck_test_push(&wanted));
    desk_framecheck_test_scan(test, &seen);
    CHECK_EQ_U64(test, seen.count, 1u);
    CHECK_EQ_U64(test, seen.other, 0u);
    CHECK_EQ_U64(test, seen.rows[0].request_num, 41u);
    CHECK_EQ_U64(test, seen.rows[0].outcome, FRAMECHECK_MATCH);
    CHECK_EQ_U64(test, seen.rows[0].differing, 0u);
    CHECK_EQ_MEM(test, seen.rows[0].digest, sizeof seen.rows[0].digest, pixel_hash, sizeof pixel_hash);
    CHECK(test, desk_kit_replay_matches_live(&desk_framecheck_kit));
}

static void t_desk_framecheck_missing_frame_stores_done(ctest_t *test) {
    static const unsigned char pixel[3] = {0x12u, 0x34u, 0x56u};
    static const unsigned char missing_hash[FRAMECHECK_HASH_BYTES] = {0};
    unsigned char pixel_hash[FRAMECHECK_HASH_BYTES];
    framecheck_wanted wanted;
    desk_framecheck_seen seen;
    CHECK(test, desk_framecheck_test_start());
    CHECK(test, sha256_of(pixel, sizeof pixel, pixel_hash));
    desk_framecheck_test_wanted(&wanted, 42u, missing_hash, pixel_hash);
    CHECK(test, desk_framecheck_test_push(&wanted));
    desk_framecheck_test_scan(test, &seen);
    CHECK_EQ_U64(test, seen.count, 1u);
    CHECK_EQ_U64(test, seen.other, 0u);
    CHECK_EQ_U64(test, seen.rows[0].request_num, 42u);
    CHECK_EQ_U64(test, seen.rows[0].outcome, FRAMECHECK_FRAME_MISSING);
    CHECK_EQ_U64(test, seen.rows[0].differing, 0u);
    CHECK_EQ_MEM(test, seen.rows[0].digest, sizeof seen.rows[0].digest, missing_hash, sizeof missing_hash);
}

CTEST_SUITE("desk_framecheck",
            {"desk_framecheck_hash_match_stores_one_done",
             t_desk_framecheck_hash_match_stores_one_done},
            {"desk_framecheck_missing_frame_stores_done",
             t_desk_framecheck_missing_frame_stores_done})
