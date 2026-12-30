#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/tests/version_kit.h"

enum { ROW_BYTES = 40, ROW_COUNT_AT = 4, ROW_HEAD_AT = 8, BODY_AT = RAWFILE_FRAME_BYTES, STEP = 8, FILE_CAP = 262144 };

enum { KIND_AT = RAWFILE_EVENT_HEAD_AT + 4, CRAFTED_BYTE = 0xCC };

static _Alignas(8) unsigned char file_bytes[FILE_CAP];

const evhost_code version_kit_codes[VERSION_PROGRAMS][VERSION_SYSTEMS] = {
    {{.digest = {[31] = 0xA1}, .form = EV_VERSION_PROGRAM}, {.digest = {[0] = 0xB1}, .form = EV_VERSION_SHARED_OBJECT}},
    {{.digest = {[31] = 0xA2}, .form = EV_VERSION_PROGRAM}, {.digest = {[0] = 0xB2}, .form = EV_VERSION_PROGRAM}},
    {{.digest = {[31] = 0xA1}, .form = EV_VERSION_PROGRAM}, {.digest = {[0] = 0xB3}, .form = EV_VERSION_SHARED_OBJECT}},
};

evhost_config version_kit_config(uint32_t program) {
    evhost_config config = evhost_kit_config(&pair_application);
    config.codes = version_kit_codes[program];
    config.code_count = VERSION_SYSTEMS;
    return config;
}

bool version_kit_run(const evhost_config *config, uint64_t value) {
    bool done = evhost_kit_open(config, NULL) == EVHOST_OK;
    done = done && evhost_kit_ask(value, ACT_ORDER) == EVHOST_OK && evhost_kit_job(value) == EVHOST_OK;
    done = done && evhost_kit_ask(value, ACT_REFUSE) == EVHOST_OK && evhost_kit_ask(value, ACT_EFFECT) == EVHOST_OK;
    done = done && kit_drain(NULL) == EVHOST_IDLE;
    evhost_close(&kit_host);
    return done;
}

static uint64_t next_seq(uint16_t system) {
    uint32_t count = kit_walk();
    uint64_t next = 1;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        if (version_kit_plain(&kit_records[index]) && kit_records[index].system == system) next = kit_records[index].seq + 1u;
    }
    return next;
}

bool version_kit_craft(uint16_t system, uint16_t index) {
    uint64_t seq = next_seq(system);
    uint16_t number = system;
    ev_version version = {.index = index, .form = EV_VERSION_PROGRAM};
    unsigned char payload[sizeof version];
    ev_bytes bytes = {.bytes = payload, .len = sizeof payload, .reserved = 0};
    memset(version.digest, CRAFTED_BYTE, sizeof version.digest);
    memcpy(payload, &version, sizeof payload);
    number++;
    return kit_craft_payload(number, EV_KIND_VERSION, seq, bytes) == RAWFILE_OK;
}

bool version_kit_plain(const kit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static bool tells(uint32_t index, const kit_record *asked) {
    const kit_record *record = &kit_records[index];
    if (record->type != RAWFILE_EVENT || record->kind != EV_KIND_VERSION) return false;
    return record->system == asked->system && kit_told[index].index == asked->number;
}

const ev_version *version_kit_behind(uint32_t index) {
    const kit_record *asked = &kit_records[index];
    for (uint32_t before = index; before > 0; before--) {
        if (tells(before - 1u, asked)) return &kit_told[before - 1u];
    }
    return NULL;
}

bool version_kit_explained(uint32_t from, uint32_t count) {
    for (uint32_t index = from; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (!version_kit_plain(record) || record->number == 0) continue;
        if (version_kit_behind(index) == NULL) return false;
    }
    return count <= KIT_RECORDS;
}

static bool is_code(const ev_version *version, const evhost_code *code) {
    if (version == NULL || version->index == 0 || version->form != code->form) return false;
    return memcmp(version->digest, code->digest, sizeof version->digest) == 0;
}

bool version_kit_written_by(uint32_t from, uint32_t count, uint32_t program) {
    const evhost_code *codes = version_kit_codes[program];
    for (uint32_t index = from; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        bool tells_itself = record->kind == EV_KIND_VERSION;
        if (!version_kit_plain(record)) continue;
        if (tells_itself != (record->number == 0)) return false;
        if (!is_code(tells_itself ? &kit_told[index] : version_kit_behind(index), &codes[record->system])) return false;
    }
    return from < count && count <= KIT_RECORDS;
}

static bool row_of(uint16_t entries, unsigned char *row) {
    uint32_t count = entries;
    uint16_t known = entries < ev_rt_catalog.entry_count ? entries : ev_rt_catalog.entry_count;
    memset(row, 0, ROW_BYTES);
    memcpy(row + ROW_COUNT_AT, &count, sizeof count);
    if (!evcat_head(&ev_rt_catalog, known, row + ROW_HEAD_AT)) return false;
    if (entries > known) row[ROW_HEAD_AT] ^= CRAFTED_BYTE;
    return true;
}

static uint32_t change_rows(const kit_record *record, const unsigned char *old_row, const unsigned char *new_row) {
    unsigned char *place = file_bytes + record->offset;
    uint32_t changed = 0;
    for (uint32_t row = BODY_AT; row + ROW_BYTES <= record->size; row += STEP) {
        if (memcmp(place + row, old_row, ROW_BYTES) != 0) continue;
        memcpy(place + row, new_row, ROW_BYTES);
        changed++;
    }
    return rawfile_seal(place, record->size) ? changed : 0;
}

uint32_t version_kit_rows(uint16_t entries, uint16_t wanted) {
    unsigned char old_row[ROW_BYTES];
    unsigned char new_row[ROW_BYTES];
    uint32_t count = kit_walk();
    uint32_t changed = 0;
    uint64_t size = 0;
    if (!row_of(entries, old_row) || !row_of(wanted, new_row) || !kit_read_file(file_bytes, FILE_CAP, &size)) return 0;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        if (kit_records[index].type == RAWFILE_OPEN) changed += change_rows(&kit_records[index], old_row, new_row);
    }
    return kit_write_file(file_bytes, size) ? changed : 0;
}

bool version_kit_rename(uint16_t kind, uint16_t wanted) {
    uint32_t count = kit_walk();
    uint64_t size = 0;
    bool sealed = kit_read_file(file_bytes, FILE_CAP, &size);
    for (uint32_t index = 0; index < count && index < KIT_RECORDS && sealed; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT || record->kind != kind) continue;
        memcpy(file_bytes + record->offset + KIND_AT, &wanted, sizeof wanted);
        sealed = rawfile_seal(file_bytes + record->offset, record->size);
    }
    return sealed && kit_write_file(file_bytes, size);
}
