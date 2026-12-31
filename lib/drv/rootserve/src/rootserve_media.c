#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "lib/drv/rootserve/rootserve.h"

static const char MEDIA_SUFFIX[] = "/media";
static const char EXPORTS_SUFFIX[] = "/exports";
static const char NO_EXPORTS[] = "cannot use the export directory, so no case can be exported: ";
static const char NO_FILES[] = "cannot use the media directory, so no media file can be served: ";
static const char NO_PORT[] = "cannot listen for media on 127.0.0.1; going on without it";
enum { MEDIA_CAP_GIB = 10, EXPORTS_CAP_MIB = 256, MEDIA_FLOOR_GIB = 20 };
static const uint64_t MEDIA_CAP_BYTES = (uint64_t)MEDIA_CAP_GIB * CORE_BYTES_PER_GIB;
static const uint64_t EXPORTS_CAP_BYTES = (uint64_t)EXPORTS_CAP_MIB * CORE_BYTES_PER_MIB;
static const uint64_t MEDIA_FLOOR_BYTES = (uint64_t)MEDIA_FLOOR_GIB * CORE_BYTES_PER_GIB;

typedef struct root_shelf {
    const char *suffix;
    const char *problem;
    media_store *store;
    uint64_t cap_bytes;
    uint8_t place;
} root_shelf;

static void open_shelf(const root_crew *crew, const root_shelf *shelf) {
    const root_world *world = crew->world;
    root_memory *memory = crew->memory;
    media_store_config config = {.reserve_bytes = MEDIA_FLOOR_BYTES, .cap_bytes = shelf->cap_bytes,
                                 .part_bytes = MEDIA_PART_BYTES_MAX};
    if (root_path_with(memory->path, memory->args.dir, shelf->suffix) &&
        world->open(world->context, shelf->place, memory->path, &config.files) &&
        media_store_init(shelf->store, &config)) {
        return;
    }
    root_warn_on(crew, shelf->problem, core_str_from_cstr(memory->path));
}

bool root_exports_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const root_shelf shelf = {.suffix = EXPORTS_SUFFIX, .problem = NO_EXPORTS, .store = &memory->media.kept_exports,
                              .cap_bytes = EXPORTS_CAP_BYTES, .place = ROOT_PLACE_EXPORTS};
    exports_config config = {.host = &memory->host, .store = &memory->media.kept_exports, .mono = crew->world->mono,
                             .source = memory->media.source, .kinds = memory->wiring.exports};
    if (!root_exports_bound(&memory->wiring)) return true;
    open_shelf(crew, &shelf);
    return exports_init(&memory->media.maker, &config);
}

static const mserve_keys_ops root_media_keys_ops = {.keys = root_keys_of};

bool root_media_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const edge_access_config *edge = &memory->access.edge;
    const root_shelf shelf = {.suffix = MEDIA_SUFFIX, .problem = NO_FILES, .store = &memory->media.stored,
                              .cap_bytes = MEDIA_CAP_BYTES, .place = ROOT_PLACE_MEDIA};
    mserve_config config = {.host = &memory->host, .listener = crew->world->media_listener, .mono = crew->world->mono,
                            .wall = crew->world->wall, .keys_ops = &root_media_keys_ops, .keys_context = memory,
                            .kinds = memory->wiring.media, .media = &memory->media.stored,
                            .exports = &memory->media.kept_exports, .page = memory->media.page,
                            .script = memory->media.script, .fate = memory->media.fate,
                            .uploads = memory->media.fate.look != NULL};
    if (memory->args.media_port == 0 || !root_media_bound(&memory->wiring)) return true;
    config.site.origin = memory->args.media_origin;
    config.site.token = (edgetoken_config_t){edge->issuer, edge->audience};
    open_shelf(crew, &shelf);
    return mserve_init(&memory->media.server, &config);
}

static bool known(const void *context, const unsigned char *hash) {
    const mserve_fate *fate = context;
    return fate->look(fate->context, hash) != MSERVE_FATE_UNKNOWN;
}

static void say_strays(const root_crew *crew) {
    root_media *media = &crew->memory->media;
    const media_index index = {.context = &media->fate, .known = known};
    media_usage strays;
    core_buf_t line;
    if (media->fate.look == NULL || media_orphans(&media->stored, &index, &strays) != MEDIA_OK || strays.files == 0) return;
    root_line_open(crew, &line);
    root_line_put(&line, "media files that no record knows, left in place: ");
    core_buf_put_u64(&line, strays.files);
    root_line_put(&line, " with ");
    core_buf_put_u64(&line, strays.bytes);
    root_line_put(&line, " bytes");
    root_line_say(crew, &line, true);
}

void root_media_note(const root_crew *crew) {
    root_media *media = &crew->memory->media;
    const uint32_t files = mserve_owed(&media->server) + exports_owed(&media->maker);
    core_buf_t line;
    if (media->strays_due && !crew->memory->shut) {
        media->strays_due = false;
        say_strays(crew);
    }
    if ((files > 0) == media->owing) return;
    media->owing = files > 0;
    root_line_open(crew, &line);
    if (media->owing) {
        root_line_put(&line, "could not remove a file, trying again; files to remove: ");
        core_buf_put_u64(&line, files);
    } else {
        root_line_put(&line, "every file that was to be removed is gone");
    }
    root_line_say(crew, &line, true);
}

static void listen_anew(const root_crew *crew) {
    root_media *media = &crew->memory->media;
    uint16_t port = crew->memory->args.media_port;
    core_buf_t line;
    if (crew->memory->shut) media->strays_due = true;
    else say_strays(crew);
    media->listening = mserve_listen(&media->server, &port);
    if (!media->listening) {
        root_warn(crew, NO_PORT);
        return;
    }
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, "serving media on http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, "/media");
    root_line_say(crew, &line, false);
}

void root_media_listen(const root_crew *crew) {
    root_media *media = &crew->memory->media;
    if (media->server.config.host == NULL) return;
    if (crew->memory->held.media) {
        media->listening = true;
        return;
    }
    listen_anew(crew);
}
