#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/bench/phase3/case_text.h"
#include "tools/bench/phase3/phase3_record.h"
#include "tools/e2e/app/e2e_app.h"

enum { STORE_BYTES = E2E_KIT_DATA + 1048576, CHUNK_BYTES = 65536, WHY_BYTES = 1024, TRANSCRIPT_BYTES = 8388608, SIM_FILES = 8 };

static e2e_runner runner;
static case_file file;
static simfs_t disk;
static _Alignas(16) unsigned char store[STORE_BYTES];
static char transcript_room[TRANSCRIPT_BYTES];
static char why_room[WHY_BYTES];
static char recorded[PHASE3_RECORD_BYTES];
static size_t recorded_bytes;

static bool no_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static bool run_case(void) {
    core_buf_t why;
    core_buf_t transcript;
    size_t size = e2e_disk_bytes();
    size_t need = size == 0 ? 0 : simfs_storage_bytes(SIM_FILES, size);
    core_str_t text = {(const char *)phase3_case_text, phase3_case_text_len};
    if (need == 0 || need > sizeof store || !simfs_init(&disk, (simfs_storage){store, need}, SIM_FILES, size)) return false;
    if (!core_buf_init(&why, why_room, sizeof why_room) || case_read(&file, text, &why) != CASE_OK) return false;
    if (!core_buf_init(&transcript, transcript_room, sizeof transcript_room)) return false;
    e2e_prepare(&runner, simfs_port(&disk), (e2e_bodies){NULL, no_body});
    return e2e_run(&runner, &file, &transcript) == E2E_OK;
}

static bool take_file(void) {
    ports_kfs_t port = simfs_port(&disk);
    size_t length = 0;
    size_t used = 0;
    do {
        size_t room = sizeof recorded - used < CHUNK_BYTES ? sizeof recorded - used : CHUNK_BYTES;
        if (room == 0 || port.ops->read_at(port.ctx, e2e_file_name(), (ports_kfs_window_t){used, recorded + used, room}, &length) != PORTS_KFS_OK) {
            return false;
        }
        used += length;
    } while (length == CHUNK_BYTES);
    recorded_bytes = used;
    return true;
}

core_str_t phase3_record(void) {
    if (recorded_bytes == 0 && (!run_case() || !take_file())) return (core_str_t){NULL, 0};
    return (core_str_t){recorded, recorded_bytes};
}
