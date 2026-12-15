#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"

enum { UPLOADS = 3, PARTS = 4, PART_BYTES = 8, OP_BYTES = 4, OPS = 6, KEPT = 16, DIE_STEPS = 9, SPACE_SLACK = 64 };

typedef struct model_part {
    unsigned char bytes[PART_BYTES];
    size_t len;
} model_part;

typedef struct model_write {
    uint32_t upload;
    uint32_t part;
    model_part attempt;
} model_write;

typedef struct model_state {
    model_part staging[UPLOADS][PARTS];
    unsigned char kept[KEPT][MEDIA_HASH_BYTES];
    uint32_t kept_count;
    model_write pending;
    bool dying;
    bool tight;
} model_state;

static model_state model;
static unsigned char content[PARTS * PART_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool loose(void) {
    return model.dying || model.tight;
}

static void keep_hash(const unsigned char *hash) {
    if (model.kept_count >= KEPT) return;
    memcpy(model.kept[model.kept_count], hash, MEDIA_HASH_BYTES);
    model.kept_count++;
}

static void op_write(const uint8_t *step) {
    uint32_t upload = step[1] % UPLOADS;
    uint32_t part = step[2] % (PARTS + 1u) == PARTS ? MEDIA_PARTS_MAX : step[2] % (PARTS + 1u);
    size_t len = step[3] % (PART_BYTES + 2u);
    bool valid = part < MEDIA_PARTS_MAX && len >= 1 && len <= PART_BYTES;
    media_outcome outcome;
    mediakit_fill(mediakit_body, len, step[3]);
    model.pending = (model_write){.upload = upload, .part = part, .attempt = {.len = valid ? len : 0}};
    if (valid) memcpy(model.pending.attempt.bytes, mediakit_body, len);
    mediakit_let(upload + 1u);
    outcome = media_part_write(&mediakit_store, (media_part_id){.upload = upload + 1u, .part = part}, mediakit_body, len);
    if (!valid) {
        require(outcome == MEDIA_REFUSED);
        return;
    }
    require(outcome == MEDIA_OK || (loose() && outcome != MEDIA_REFUSED));
    if (outcome == MEDIA_OK) model.staging[upload][part] = model.pending.attempt;
}

static size_t model_total(uint32_t upload, uint32_t count) {
    size_t total = 0;
    for (uint32_t part = 0; part < count; part++) {
        size_t len = model.staging[upload][part].len;
        bool fits = part + 1u < count ? len == PART_BYTES : len >= 1;
        if (!fits) return 0;
        memcpy(content + total, model.staging[upload][part].bytes, len);
        total += len;
    }
    return total;
}

static void check_stored(uint32_t upload, uint32_t count, size_t total) {
    unsigned char hash[MEDIA_HASH_BYTES];
    require(mediakit_stored.bytes == total && mediakit_stored.part_count == count);
    mediakit_digest(content, total, hash);
    require(memcmp(hash, mediakit_stored.whole, MEDIA_HASH_BYTES) == 0);
    require(mediakit_stored.type == media_sniff(content, model.staging[upload][0].len));
    require(!mediakit_stored.staging_left || model.dying);
    for (uint32_t part = 0; part < count; part++) {
        model_part *slot = &model.staging[upload][part];
        mediakit_digest(slot->bytes, slot->len, hash);
        require(memcmp(hash, mediakit_stored.parts[part], MEDIA_HASH_BYTES) == 0);
        keep_hash(hash);
        if (!mediakit_stored.staging_left) slot->len = 0;
    }
}

static void op_done(const uint8_t *step) {
    uint32_t upload = step[1] % UPLOADS;
    uint32_t count = step[2] % (PARTS + 1u);
    size_t total = count == 0 ? 0 : model_total(upload, count);
    media_outcome outcome = media_done(&mediakit_store, upload + 1u, count, &mediakit_stored);
    if (count == 0) {
        require(outcome == MEDIA_REFUSED);
        return;
    }
    require(outcome == (total == 0 ? MEDIA_INCOMPLETE : MEDIA_OK) || (loose() && total != 0 && outcome != MEDIA_REFUSED));
    if (outcome == MEDIA_OK) check_stored(upload, count, total);
    if (outcome != MEDIA_OK) require(mediakit_stored.bytes == 0 && mediakit_stored.part_count == 0);
}

static void op_sweep(const uint8_t *step) {
    uint32_t open[UPLOADS];
    uint32_t count = 0;
    for (uint32_t upload = 0; upload < UPLOADS; upload++) {
        if (((step[1] >> upload) & 1u) == 0) continue;
        open[count] = upload + 1u;
        count++;
    }
    require(media_sweep(&mediakit_store, open, count) == MEDIA_OK || model.dying);
    if (model.dying) return;
    for (uint32_t upload = 0; upload < UPLOADS; upload++) {
        if (((step[1] >> upload) & 1u) != 0) continue;
        for (uint32_t part = 0; part < PARTS; part++) model.staging[upload][part].len = 0;
    }
}

static void op_drop(const uint8_t *step) {
    unsigned char hash[MEDIA_HASH_BYTES];
    media_outcome outcome;
    uint32_t left = 0;
    if (model.kept_count == 0) return;
    memcpy(hash, model.kept[step[1] % model.kept_count], MEDIA_HASH_BYTES);
    outcome = media_drop(&mediakit_store, hash);
    require(outcome == MEDIA_OK || (model.dying && outcome == MEDIA_DISK));
    for (uint32_t index = 0; index < model.kept_count; index++) {
        if (memcmp(model.kept[index], hash, MEDIA_HASH_BYTES) == 0) continue;
        memmove(model.kept[left], model.kept[index], MEDIA_HASH_BYTES);
        left++;
    }
    model.kept_count = left;
}

static void op_fault(const uint8_t *step) {
    uint64_t free_bytes = 0;
    if (step[1] % 2u == 0) {
        model.dying = mediakit_fault(SIMFS_FAULT_DIE, step[2] % DIE_STEPS + 1u);
        return;
    }
    if (model.tight || simfs_free_bytes(&mediakit_fs, &free_bytes) != PORTS_KFS_OK) {
        model.tight = !mediakit_fault(SIMFS_FAULT_NO_SPACE, MEDIAKIT_DATA_BYTES);
        return;
    }
    model.tight = mediakit_fault(SIMFS_FAULT_NO_SPACE, MEDIAKIT_DATA_BYTES - free_bytes + step[2] % SPACE_SLACK);
}

static bool pending_is(uint32_t upload, uint32_t part) {
    return model.pending.upload == upload && model.pending.part == part && model.pending.attempt.len != 0;
}

static void reconcile(uint32_t upload, uint32_t part) {
    model_part *slot = &model.staging[upload][part];
    core_str_t name = mediakit_staging_name(upload + 1u, part);
    if (!mediakit_exists(name)) {
        slot->len = 0;
        return;
    }
    if (slot->len != 0 && mediakit_holds(name, slot->bytes, slot->len)) return;
    require(pending_is(upload, part) && mediakit_holds(name, model.pending.attempt.bytes, model.pending.attempt.len));
    *slot = model.pending.attempt;
}

static void restart(void) {
    media_store_config config = mediakit_store.config;
    require(simfs_revive(&mediakit_fs) && media_store_init(&mediakit_store, &config));
    model.dying = false;
    model.tight = false;
    for (uint32_t upload = 0; upload < UPLOADS; upload++) {
        for (uint32_t part = 0; part < PARTS; part++) reconcile(upload, part);
    }
}

static void check_directory(void) {
    mediakit_census census = mediakit_count();
    uint32_t staged = 0;
    size_t bytes = 0;
    for (uint32_t upload = 0; upload < UPLOADS; upload++) {
        for (uint32_t part = 0; part < PARTS; part++) {
            model_part *slot = &model.staging[upload][part];
            if (slot->len == 0) continue;
            require(mediakit_holds(mediakit_staging_name(upload + 1u, part), slot->bytes, slot->len));
            staged++;
        }
    }
    require(census.finals == mediakit_store.used.files && census.final_bytes == mediakit_store.used.bytes);
    require(census.unsound == 0 && census.others == 0 && census.stagings == staged);
    for (uint32_t index = 0; index < model.kept_count; index++) {
        require(media_part_read(&mediakit_store, model.kept[index], &mediakit_window, &bytes));
    }
}

static void run_op(const uint8_t *step) {
    model.pending.attempt.len = 0;
    switch (step[0] % OPS) {
    case 0:
        op_write(step);
        break;
    case 1:
        op_done(step);
        break;
    case 2:
        op_sweep(step);
        break;
    case 3:
        op_fault(step);
        return;
    case 4:
        op_drop(step);
        break;
    default:
        restart();
        break;
    }
    if (model.dying) restart();
    check_directory();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&model, 0, sizeof model);
    require(mediakit_start(PART_BYTES, 0));
    for (size_t offset = 0; offset + OP_BYTES <= size; offset += OP_BYTES) run_op(data + offset);
    if (model.dying || model.tight) restart();
    check_directory();
    require(media_sweep(&mediakit_store, NULL, 0) == MEDIA_OK);
    require(mediakit_count().stagings == 0);
    return 0;
}
