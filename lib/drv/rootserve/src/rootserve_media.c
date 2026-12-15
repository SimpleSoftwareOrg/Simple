#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static const char MEDIA_SUFFIX[] = "/media";
static const char NO_FILES[] = "cannot use the media directory, so no media file can be served: ";
static const char NO_PORT[] = "cannot listen for media on 127.0.0.1; going on without it";
static const uint64_t MEDIA_CAP_BYTES = 20ull * 1024u * 1024u * 1024u;
static const uint64_t MEDIA_FLOOR_BYTES = 20ull * 1024u * 1024u * 1024u;

static void open_media(const root_crew *crew) {
    const root_world *world = crew->world;
    root_memory *memory = crew->memory;
    media_store_config config = {.reserve_bytes = MEDIA_FLOOR_BYTES, .cap_bytes = MEDIA_CAP_BYTES,
                                 .part_bytes = MEDIA_PART_BYTES_MAX};
    if (root_path_with(memory->path, memory->args.dir, MEDIA_SUFFIX) &&
        world->open(world->context, ROOT_PLACE_MEDIA, memory->path, &config.files) &&
        media_store_init(&memory->media.stored, &config)) {
        return;
    }
    (void)root_fail_on(crew, NO_FILES, core_str_from_cstr(memory->path));
}

bool root_media_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    const edge_access_config *edge = &memory->access.edge;
    mserve_config config = {.host = &memory->host, .listener = crew->world->media_listener, .mono = crew->world->mono,
                            .wall = crew->world->wall, .keys = root_keys_of, .keys_context = memory,
                            .kinds = memory->wiring.media, .media = &memory->media.stored,
                            .exports = &memory->media.exports, .page = memory->media.page,
                            .script = memory->media.script};
    if (memory->args.media_port == 0 || !root_media_bound(&memory->wiring)) return true;
    config.site.origin = memory->args.media_origin;
    config.site.token = (edgetoken_config_t){edge->issuer, edge->audience};
    open_media(crew);
    return mserve_init(&memory->media.server, &config);
}

void root_media_listen(const root_crew *crew) {
    root_media *media = &crew->memory->media;
    uint16_t port = crew->memory->args.media_port;
    core_buf_t line;
    if (media->server.config.host == NULL) return;
    media->listening = mserve_listen(&media->server, &port);
    if (!media->listening) {
        (void)root_fail(crew, NO_PORT);
        return;
    }
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, "serving media on http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, "/media");
    root_line_say(crew, &line, false);
}
