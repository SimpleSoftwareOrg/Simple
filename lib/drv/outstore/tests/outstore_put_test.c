#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40,
    LARGE_LEN = 101
};

static const char digest_a_hex[] = "e33cdf9c7f7120b98e8c78408953e07f2ecd183006b5606df349b4c212acf43e";
static const char digest_empty_hex[] = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

static ports_foreign_err fake_read_once(void *context, core_str_t name, ports_foreign_room *room) {
    (void)context;
    if (core_str_eq(name, core_str_from_cstr("good"))) {
        if (room->cap < LETTER_LEN) return PORTS_FOREIGN_E_TOO_BIG;
        memset(room->bytes, 'a', LETTER_LEN);
        room->len = LETTER_LEN;
        return PORTS_FOREIGN_OK;
    }
    if (core_str_eq(name, core_str_from_cstr("missing"))) return PORTS_FOREIGN_E_NOT_FOUND;
    if (core_str_eq(name, core_str_from_cstr("link"))) return PORTS_FOREIGN_E_NOT_PLAIN;
    if (core_str_eq(name, core_str_from_cstr("big"))) return PORTS_FOREIGN_E_TOO_BIG;
    return PORTS_FOREIGN_E_IO;
}

static const ports_foreign_ops fake_foreign_ops = {.read_once = fake_read_once};

static void t_the_same_twice_is_one_file(ctest_t *test) {
    char bytes[LETTER_LEN];
    char hex[OUTSTORE_NAME_BYTES];
    outindex_digest digest;
    int32_t descriptor = 0;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(bytes, 'a', sizeof bytes);
    const uint64_t before = outstore_kit_steps(OUTBOOK_MEMORY);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){bytes, sizeof bytes}, &owner, &digest), OUTSTORE_OK);
    outstore_kit_hex(hex, &digest);
    CHECK(test, strcmp(hex, digest_a_hex) == 0);
    CHECK_EQ_U64(test, outstore_kit_steps(OUTBOOK_MEMORY), before);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){NULL, 0u}, &owner, &digest), OUTSTORE_OK);
    outstore_kit_hex(hex, &digest);
    CHECK(test, strcmp(hex, digest_empty_hex) == 0);
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(0), &digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 100);
    const outindex_digest a_digest = outstore_kit_letter('a');
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bytes, LETTER_LEN - 1u}));
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){bytes, sizeof bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_U64(test, outstore_kit_read_raw(OUTBOOK_MEMORY, &a_digest, outstore_kit_room(0), OUTSTORE_KIT_ROOM_BYTES), LETTER_LEN);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_large_one_goes_to_disk(ctest_t *test) {
    char large[LARGE_LEN];
    uint8_t small_room[64];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore_kit_reset();
    CHECK(test, outstore_kit_init_store(0, 100u, 100u));
    memset(large, 'z', sizeof large);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){large, sizeof large}, &owner, &digest), OUTSTORE_OK);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &digest) && outstore_kit_has(OUTBOOK_DISK, &digest));
    outstore_config small_cfg = outstore_kit_store(0)->config;
    small_cfg.room = small_room;
    small_cfg.room_bytes = sizeof small_room;
    CHECK(test, outstore_init(outstore_kit_store(0), &small_cfg));
    const outindex_digest too_big = outstore_kit_digest(large, 65u);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){large, 65u}, &owner, &digest), OUTSTORE_TOO_LARGE);
    CHECK(test, !outstore_kit_has(OUTBOOK_MEMORY, &too_big) && !outstore_kit_has(OUTBOOK_DISK, &too_big));
    CHECK_EQ_U64(test, outstore_kit_row_count(1), 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static bool pinned_has_digest(const outindex_pinned *pinned, const outindex_digest *digest) {
    for (size_t spot = 0u; spot < pinned->count; spot++) {
        if (outstore_kit_digest_eq(&pinned->digests[spot], digest)) return true;
    }
    return false;
}

static bool any_place_pins(outindex *index, const outindex_digest *digest) {
    if (outindex_hold(index) != OUTINDEX_OK) return true;
    bool found = false;
    for (uint32_t place = 0u; place < OUTINDEX_PLACES && !found; place++) {
        outindex_pinned pinned;
        if (outindex_pins(index, place, &pinned) != OUTINDEX_OK) {
            outindex_release(index);
            return true;
        }
        found = pinned_has_digest(&pinned, digest);
    }
    outindex_release(index);
    return found;
}

static void check_full_disk_clean(ctest_t *test, const outindex_digest *digest) {
    CHECK(test, outstore_kit_state_eq("abc", ""));
    CHECK(test, outstore_kit_rows_eq(1, "abc"));
    CHECK(test, !any_place_pins(outstore_kit_index(1), digest));
    CHECK_EQ_U64(test, outstore_kit_store(0)->waiting_count, 0u);
}

static void t_a_full_disk_is_no_red(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = true};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(d_bytes, 'd', sizeof d_bytes);
    const outindex_digest d_digest = outstore_kit_letter('d');
    CHECK(test, outstore_kit_fault(OUTBOOK_MEMORY, SIMFS_FAULT_NO_SPACE, 120u));
    CHECK(test, outstore_kit_fault(OUTBOOK_DISK, SIMFS_FAULT_NO_SPACE, 0u));
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_NO_ROOM);
    check_full_disk_clean(test, &d_digest);
    CHECK(test, outstore_kit_fault(OUTBOOK_DISK, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("abc", "d"));
    CHECK(test, outstore_kit_fault(OUTBOOK_MEMORY, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_OK);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_from_a_file(ctest_t *test) {
    const ports_foreign foreign = {.ops = &fake_foreign_ops, .context = NULL};
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outindex_digest digest;
    outstore_kit_reset();
    const outstore_source good = {.files = &foreign, .name = core_str_from_cstr("good")};
    const outstore_source missing = {.files = &foreign, .name = core_str_from_cstr("missing")};
    const outstore_source link = {.files = &foreign, .name = core_str_from_cstr("link")};
    const outstore_source big = {.files = &foreign, .name = core_str_from_cstr("big")};
    CHECK_EQ_I64(test, outstore_put_file(outstore_kit_store(0), &good, &owner, &digest), OUTSTORE_OK);
    const outindex_digest expected = outstore_kit_letter('a');
    CHECK(test, outstore_kit_digest_eq(&digest, &expected));
    CHECK_EQ_I64(test, outstore_put_file(outstore_kit_store(0), &missing, &owner, &digest), OUTSTORE_NOT_GIVEN);
    CHECK_EQ_I64(test, outstore_put_file(outstore_kit_store(0), &link, &owner, &digest), OUTSTORE_NOT_GIVEN);
    CHECK_EQ_I64(test, outstore_put_file(outstore_kit_store(0), &big, &owner, &digest), OUTSTORE_TOO_LARGE);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_rows_come_in_order(ctest_t *test) {
    char word[16];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore_kit_reset();
    for (uint32_t number = 1u; number <= OUTSTORE_WAITING + 1u; number++) {
        const int32_t len = snprintf(word, sizeof word, "%u", number);
        CHECK(test, len > 0);
        CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){word, (size_t)len}, &owner, &digest), OUTSTORE_OK);
    }
    CHECK_EQ_U64(test, outstore_kit_row_count(1), OUTSTORE_WAITING);
    const outindex_result extra = {
        .key = outstore_kit_letter('a'),
        .digest = digest,
        .workspace = 7u,
        .edit = 9u,
        .hour = OUTSTORE_KIT_HOUR,
    };
    CHECK_EQ_I64(test, outstore_note(outstore_kit_store(0), &extra, 1u), OUTSTORE_OK);
    CHECK_EQ_U64(test, outstore_kit_row_count(1), OUTSTORE_WAITING + 2u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_known_output_needs_the_lock_only_for_a_pin(ctest_t *test) {
    char bytes[LETTER_LEN];
    int32_t descriptor = -1;
    outindex_digest digest;
    outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    outstore *store = outstore_kit_store(1);
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(bytes, 'a', sizeof bytes);
    const core_str_t known = {bytes, sizeof bytes};
    CHECK_EQ_I64(test, outindex_hold(outstore_kit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outstore_put(store, known, &owner, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_open(store, &digest, &descriptor), OUTSTORE_OK);
    owner.pinned = true;
    CHECK_EQ_I64(test, outstore_put(store, known, &owner, &digest), OUTSTORE_BUSY);
    CHECK_EQ_I64(test, outstore_pin(store, &digest, 1u), OUTSTORE_BUSY);
    CHECK_EQ_I64(test, outstore_note(store, NULL, 0u), OUTSTORE_BUSY);
    outindex_release(outstore_kit_index(0));
    CHECK_EQ_I64(test, outstore_put(store, known, &owner, &digest), OUTSTORE_OK);
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_a_failed_unpin_is_counted(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = true};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(d_bytes, 'd', sizeof d_bytes);
    CHECK(test, outstore_kit_fault(OUTBOOK_MEMORY, SIMFS_FAULT_NO_SPACE, 120u));
    CHECK(test, outstore_kit_fault(OUTBOOK_DISK, SIMFS_FAULT_NO_SPACE, 0u));
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_FSYNC_IO, 2u));
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest), OUTSTORE_NO_ROOM);
    CHECK_EQ_U64(test, outstore_kit_store(0)->unpin_failed, 1u);
}

CTEST_SUITE("outstore_put",
            {"the_same_twice_is_one_file", t_the_same_twice_is_one_file},
            {"a_known_output_needs_the_lock_only_for_a_pin", t_a_known_output_needs_the_lock_only_for_a_pin},
            {"a_large_one_goes_to_disk", t_a_large_one_goes_to_disk},
            {"a_full_disk_is_no_red", t_a_full_disk_is_no_red},
            {"a_failed_unpin_is_counted", t_a_failed_unpin_is_counted},
            {"from_a_file", t_from_a_file},
            {"rows_come_in_order", t_rows_come_in_order})
