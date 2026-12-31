#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/sim/simfs/simfs.h"

enum { STRAY_BYTES = 42, FIRST_HANDLE = 10, LINE_CAP = 256, STRAY_NAME_LEN = 64, FS_FILES = 4, FS_BYTES = 1024, FS_STORAGE = 16384, FILE_MODE = 0600 };

static const char STRAY_NAME[STRAY_NAME_LEN + 1] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char STRAY_SAID[] = "media files that no record knows, left in place: 1 with 42 bytes";

static _Alignas(16) unsigned char storage[FS_STORAGE];
static simfs_t media_fs;
static root_memory memory;
static root_world world;
static plis_t listener;
static uint32_t look_calls;
static uint32_t stray_lines;
static char last_line[LINE_CAP];

static int64_t opened(void *context) {
    (void)context;
    return FIRST_HANDLE;
}

static int64_t is_fine(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t binds(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)address;
    (void)port;
    return 0;
}

static int64_t listens(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    return 0;
}

static int64_t named(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = 1;
    return 0;
}

static uint32_t unknown_file(const void *context, const unsigned char *hash) {
    (void)context;
    (void)hash;
    look_calls++;
    return MSERVE_FATE_UNKNOWN;
}

static void record_line(void *context, const root_said *said) {
    const core_str_t text = said->line;
    size_t keep = text.len < sizeof last_line - 1u ? text.len : sizeof last_line - 1u;
    (void)context;
    if (!said->error) return;
    memcpy(last_line, text.ptr, keep);
    last_line[keep] = '\0';
    if (strstr(last_line, STRAY_SAID) != NULL) stray_lines++;
}

static bool setup_media(bool shut) {
    static plis_sys_t made;
    unsigned char body[STRAY_BYTES];
    ports_kfs_t files;
    media_store_config config;
    memset(&memory, 0, sizeof memory);
    memset(last_line, 0, sizeof last_line);
    memset(body, 1, sizeof body);
    look_calls = 0;
    stray_lines = 0;
    if (!simfs_init(&media_fs, (simfs_storage){storage, sizeof storage}, FS_FILES, FS_BYTES)) return false;
    files = simfs_port(&media_fs);
    if (files.ops->replace(files.ctx, core_str_from_cstr(STRAY_NAME), (ports_bytes_t){body, sizeof body}, FILE_MODE) != PORTS_KFS_OK) return false;
    config = (media_store_config){.files = files, .cap_bytes = FS_BYTES, .part_bytes = 64};
    made = plis_sys_libc;
    made.socket = opened;
    made.reuse_addr = is_fine;
    made.bind = binds;
    made.listen = listens;
    made.getsockname = named;
    if (!plis_init(&listener, &made, NULL) || !media_store_init(&memory.media.stored, &config)) return false;
    world = (root_world){.say = record_line, .media_listener = &listener};
    memory.media.server.config.host = &memory.host;
    memory.media.server.config.listener = &listener;
    memory.media.fate.look = unknown_file;
    memory.args.media_port = 1;
    memory.shut = shut;
    return true;
}

static root_crew crew_now(void) {
    return (root_crew){.world = &world, .memory = &memory, .program = "demo"};
}

static bool strays_still_deferred(void) {
    return memory.media.strays_due && look_calls == 0 && stray_lines == 0;
}

static bool strays_reported_once(void) {
    return !memory.media.strays_due && look_calls == 1u && stray_lines == 1u;
}

static void t_strays_wait_until_shut_is_cleared(ctest_t *test) {
    const root_crew crew = crew_now();
    CHECK(test, setup_media(true));
    root_media_listen(&crew);
    CHECK(test, strays_still_deferred());
    root_media_note(&crew);
    CHECK(test, strays_still_deferred());
    memory.shut = false;
    root_media_note(&crew);
    CHECK(test, strays_reported_once());
    root_media_note(&crew);
    CHECK(test, strays_reported_once());
}

static void t_strays_are_said_at_once_when_open(ctest_t *test) {
    const root_crew crew = crew_now();
    CHECK(test, setup_media(false));
    root_media_listen(&crew);
    CHECK(test, strays_reported_once());
}

CTEST_SUITE("rootserve_media",
            {"strays_wait_until_shut_is_cleared", t_strays_wait_until_shut_is_cleared},
            {"strays_are_said_at_once_when_open", t_strays_are_said_at_once_when_open})
