#include "apps/club/app/tests/club_worlds.h"

#include <stddef.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/world_money.h"
#include "apps/club/app/world_notify.h"
#include "apps/club/app/world_rich.h"
#include "apps/club/app/world_venue.h"
#include "apps/club/app/world_viva.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/sim/simfs/simfs.h"

enum { FILES = 4, FILE_ROOM = 65536, STORAGE_BYTES = 1048576, FILE_MODE = 0600 };

typedef struct recording {
    const unsigned char *bytes;
    size_t length;
} recording;

static const char FILE_NAME[] = "events.raw";
static const char *const NAMES[CLUB_WORLDS] = {"money", "notify", "rich", "venue", "viva"};

static simfs_t disk;
static evreplay replay;
static rawfile_guard guard;
static _Alignas(16) unsigned char storage[STORAGE_BYTES];

static recording recorded(club_world world) {
    switch (world) {
        case CLUB_WORLD_MONEY: return (recording){.bytes = club_world_money, .length = club_world_money_len};
        case CLUB_WORLD_NOTIFY: return (recording){.bytes = club_world_notify, .length = club_world_notify_len};
        case CLUB_WORLD_RICH: return (recording){.bytes = club_world_rich, .length = club_world_rich_len};
        case CLUB_WORLD_VENUE: return (recording){.bytes = club_world_venue, .length = club_world_venue_len};
        case CLUB_WORLD_VIVA: return (recording){.bytes = club_world_viva, .length = club_world_viva_len};
        case CLUB_WORLDS: break;
    }
    return (recording){.bytes = NULL, .length = 0};
}

static evreplay_config replay_config(void) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    config.application = club_host.application;
    config.files = simfs_port(&disk);
    config.file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config.guard = &guard;
    config.tables = club_host.tables;
    config.memory = club_host.memory.bytes;
    config.memory_bytes = club_host.memory.size;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.fold_only = true;
    return config;
}

const char *club_worlds_name(club_world world) {
    return world < CLUB_WORLDS ? NAMES[world] : "";
}

bool club_worlds_replay(club_world world) {
    recording raw = recorded(world);
    evreplay_report report;
    evreplay_config config;
    ports_kfs_t files;
    if (raw.length == 0 || !simfs_init(&disk, (simfs_storage){storage, sizeof storage}, FILES, FILE_ROOM)) return false;
    files = simfs_port(&disk);
    if (files.ops->replace(files.ctx, core_str_from_cstr(FILE_NAME), (ports_bytes_t){raw.bytes, raw.length}, FILE_MODE) != PORTS_KFS_OK) return false;
    config = replay_config();
    guard.poisoned = false;
    return evreplay_run(&replay, &config, &report) == EVREPLAY_SAME && report.records > 0 && report.skipped == 0;
}

const void *club_worlds_state(const char *selector, uint32_t bytes) {
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        uint16_t index = evreplay_selector(&replay, system, selector);
        uint32_t found = 0;
        const void *state;
        if (index == EVPLAN_NONE) continue;
        state = evreplay_state(&replay, system, index, &found);
        return found == bytes ? state : NULL;
    }
    return NULL;
}
