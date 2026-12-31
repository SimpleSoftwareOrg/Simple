#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/e2e/keys/other_jwks.h"
#include "tools/e2e/app/tests/newkit.h"

enum {
    KIT_FILES = 8,
    KIT_DATA = E2E_KIT_DATA,
    KIT_STORE = KIT_DATA + 65536,
    KIT_TRANSCRIPT = 4194304,
    KIT_EXCHANGES = 1048576,
    KIT_WHY = 1024
};

typedef struct kit_search {
    uint16_t system;
    uint16_t kind;
    newkit_record *records;
    size_t capacity;
    size_t count;
} kit_search;

static e2e_runner runner;
static case_file file;
static e2e_outside_setup setup;
static simfs_t sim;
static _Alignas(16) unsigned char store[KIT_STORE];
static _Alignas(16) unsigned char blob_store[E2E_BLOB_STORE_BYTES];
static char transcript_room[KIT_TRANSCRIPT];
static core_buf_t transcript;
static char exchange_room[KIT_EXCHANGES];
static core_buf_t exchanges;
static char line_room[NEWKIT_LINE_BYTES];
static char why_room[KIT_WHY];
static const char icash_service[] = "icash";
static const char empty_keys[] = "{\"keys\":[]}";

static bool read_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    if (core_str_eq(path, core_str_from_cstr("other_jwks.json"))) {
        core_buf_put(into, e2e_other_jwks, e2e_other_jwks_len);
        return true;
    }
    if (core_str_eq(path, core_str_from_cstr("empty_keys.json"))) {
        core_buf_put_str(into, core_str_from_cstr(empty_keys));
        return true;
    }
    return false;
}

e2e_runner *newkit_runner(void) {
    return &runner;
}

bool newkit_fresh_files(void) {
    size_t disk = e2e_disk_bytes();
    size_t need = disk == 0 ? 0 : simfs_storage_bytes(KIT_FILES, disk);
    return need != 0 && need <= sizeof store && simfs_init(&sim, (simfs_storage){store, need}, KIT_FILES, disk);
}

ports_kfs_t newkit_files(void) {
    return simfs_port(&sim);
}

void newkit_prepare(void) {
    e2e_prepare(&runner, simfs_port(&sim), (e2e_bodies){NULL, read_body});
}

static e2e_rc play(const char *text) {
    core_buf_t why;
    if (!core_buf_init(&why, why_room, sizeof why_room) || !core_buf_init(&transcript, transcript_room, sizeof transcript_room) ||
        case_read(&file, core_str_from_cstr(text), &why) != CASE_OK) {
        return E2E_E_ARG;
    }
    return e2e_run(&runner, &file, &transcript);
}

e2e_rc newkit_run_again(const char *text) {
    newkit_prepare();
    return play(text);
}

static bool arm(const newkit_icash *play) {
    const char *service = play->crash_service == NULL ? icash_service : play->crash_service;
    if (play->crash_operation == NULL) return true;
    if (!e2e_crash_place(&runner, &sim)) return false;
    if (!e2e_crash_watch(&runner, service, core_str_from_cstr(play->crash_operation))) return false;
    return play->crash_at == 0 || e2e_crash_arm(&runner, play->crash_at);
}

static bool connect(const newkit_icash *play) {
    uint32_t services = play->services == 0 ? E2E_OUTSIDE_ICASH : play->services;
    if (!e2e_outside_setup_venue(&setup, services, core_str_from_cstr(play->venue))) return false;
    e2e_prepare(&runner, simfs_port(&sim), (e2e_bodies){NULL, play->read});
    runner.serve = play->serve;
    return e2e_outside(&runner, &setup, &exchanges) &&
           e2e_outside_blobs(&runner, blob_store, sizeof blob_store) && arm(play);
}

e2e_rc newkit_play_icash(const newkit_icash *story) {
    if (!newkit_fresh_files()) return E2E_E_ARG;
    newkit_forget_exchanges();
    return newkit_play_icash_again(story);
}

e2e_rc newkit_play_icash_again(const newkit_icash *story) {
    return simfs_revive(&sim) && connect(story) ? play(story->text) : E2E_E_ARG;
}

void newkit_forget_exchanges(void) {
    (void)core_buf_init(&exchanges, exchange_room, sizeof exchange_room);
}

core_str_t newkit_exchanges(void) {
    return core_buf_str(&exchanges);
}

e2e_rc newkit_run_icash(const char *text, const char *venue, newkit_read_fn read) {
    return newkit_play_icash(&(newkit_icash){.text = text, .venue = venue, .read = read});
}

e2e_rc newkit_run(const char *text) {
    if (!newkit_fresh_files()) {
        return E2E_E_ARG;
    }
    return newkit_run_again(text);
}

const char *newkit_transcript(void) {
    return core_buf_cstr(&transcript);
}

const char *newkit_line(uint32_t step) {
    core_str_t rest = core_buf_str(&transcript);
    core_str_t line;
    core_str_t tail;
    uint32_t index = 0;
    memset(line_room, 0, sizeof line_room);
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail)) {
        if (index == step && line.len < sizeof line_room) {
            memcpy(line_room, line.ptr, line.len);
            return line_room;
        }
        rest = tail;
        index++;
    }
    return line_room;
}

bool newkit_line_starts(uint32_t step, const char *start) {
    return strncmp(newkit_line(step), start, strlen(start)) == 0;
}

bool newkit_line_holds(uint32_t step, const char *needle) {
    return strstr(newkit_line(step), needle) != NULL;
}

size_t newkit_file_bytes(void) {
    ports_kfs_t files = simfs_port(&sim);
    size_t length = 0;
    if (files.ops->read_all(files.ctx, e2e_file_name(), (ports_room_t){NULL, 0}, &length) == PORTS_KFS_E_NOT_FOUND) {
        return 0;
    }
    return length;
}

static bool keep_record(void *context, const rawfile_record *record) {
    kit_search *search = context;
    clock_tick tick = {.missed = 0, .reserved = 0};
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (!event || record->system != search->system || record->head.kind != search->kind || search->count >= search->capacity) {
        return true;
    }
    if (record->payload != NULL && record->head.len >= sizeof tick) {
        memcpy(&tick, record->payload, sizeof tick);
    }
    search->records[search->count++] = (newkit_record){record->system, record->head.kind, tick.missed, record->head.time_us};
    return true;
}

size_t newkit_records(uint16_t system, uint16_t kind, newkit_record *records, size_t capacity) {
    kit_search search = {system, kind, records, capacity, 0};
    if (hostsim_records(&runner.sim, keep_record, &search) != RAWFILE_OK) {
        return 0;
    }
    return search.count;
}
