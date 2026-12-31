#include "apps/demo/host/tests/next_kit.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "apps/demo/host/demo_rooms.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_own/posix_own.h"

enum { TURNS_MOST = 1000, FOLDER_MODE = 0700, READ_MODE = 0500 };

rootload_next next_kit;
uint64_t next_kit_skipped;
const rawfile_place next_kit_place = {.offset = 4096, .group = 12, .crc = 77};

static const rootload_host host = {.program = "demo", .rooms = demo_rooms, .pages = demo_room_pages, .own_folder_allowed = true, .local_allowed = true};

static rootswap_sight sight_of(uint64_t now_ms) {
    static posix_fs_t files;
    static ports_kfs_t data;
    posix_fs_close(&files);
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){order_kit_folder, FOLDER_MODE}) == PORTS_KFS_OK) data = posix_fs_port(&files);
    return (rootswap_sight){.now_ms = now_ms, .skipped = next_kit_skipped, .data = &data};
}

bool next_kit_let_write(bool allowed) {
    return chmod(order_kit_folder, allowed ? FOLDER_MODE : READ_MODE) == 0;
}

const char *next_kit_start_again(void) {
    const rootswap_sight sight = sight_of(0);
    const char *refusal;
    memset(&next_kit, 0, sizeof next_kit);
    next_kit.host = &host;
    next_kit.place = (rootload_place){.folder = order_kit_folder, .own_allowed = true};
    next_kit.used[0] = true;
    next_kit.used[1] = true;
    pown_mark();
    refusal = pown_open() ? rootload_answer_load(&next_kit, sight.data) : "the memory does not open";
    if (refusal == NULL) refusal = rootload_first(&next_kit);
    return refusal == NULL ? "started" : refusal;
}

bool next_kit_counts(void) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(0);
    return port->starts(port->context, &sight);
}

static void forget(const char *name) {
    static char path[ROOTLOAD_SENTENCE_BYTES * 4];
    (void)snprintf(path, sizeof path, "%s/%s", order_kit_folder, name);
    (void)remove(path);
}

const char *next_kit_start(void) {
    forget("application");
    forget("application.try");
    return next_kit_start_again();
}

rootswap_found next_kit_look(uint64_t now_ms) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    const root_config *config = NULL;
    rootswap_found found = port->look(port->context, &sight, &config);
    for (uint32_t turn = 0; found == ROOTSWAP_GOING && turn < TURNS_MOST; turn++) found = port->look(port->context, &sight, &config);
    return found == ROOTSWAP_FOUND && config == NULL ? ROOTSWAP_GOING : found;
}

rootswap_found next_kit_look_once(uint64_t now_ms) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    const root_config *config = NULL;
    return port->look(port->context, &sight, &config);
}

bool next_kit_begin(uint64_t now_ms) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    return port->begins(port->context, &sight, &next_kit_place);
}

bool next_kit_settle(uint64_t now_ms, const rootswap_ended *how) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    return port->settled(port->context, &sight, how);
}

bool next_kit_instead(void) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const root_config *config = NULL;
    return port->instead(port->context, &config) && config != NULL;
}

bool next_kit_wants_back(uint64_t now_ms) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    return port->wants_back(port->context, &sight);
}

void next_kit_end(rootswap_ended how) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    port->ended(port->context, &how);
}

bool next_kit_switch(uint64_t now_ms) {
    const rootswap_ended how = {.end = ROOTSWAP_SWITCHED, .sentence = ""};
    if (next_kit_look(now_ms) != ROOTSWAP_FOUND || !next_kit_begin(now_ms) || !next_kit_settle(now_ms, &how)) return false;
    next_kit_end(how);
    return true;
}

bool next_kit_runs(order_kit_file file) {
    uint8_t digest[SHA256_BYTES];
    const rootload *running = &next_kit.files[next_kit.running];
    return sha256_of(file.bytes, file.size, digest) && memcmp(running->order.digest, digest, sizeof digest) == 0;
}

bool next_kit_stop(uint64_t now_ms) {
    const rootswap_port held = rootload_next_port(&next_kit);
    const rootswap_port *port = &held;
    const rootswap_sight sight = sight_of(now_ms);
    return port->stopped(port->context, &sight);
}

const rootanswer *next_kit_answer(void) {
    static rootanswer answer;
    static char text[ROOTANSWER_TEXT_BYTES];
    const rootswap_sight sight = sight_of(0);
    const ports_kfs_t *data = sight.data;
    size_t length = 0;
    memset(&answer, 0, sizeof answer);
    if (data->ops->read_all(data->ctx, core_str_from_cstr("application"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return &answer;
    if (!rootanswer_read((core_str_t){text, length}, &answer)) memset(&answer, 0, sizeof answer);
    return &answer;
}
