#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootpages/src/rootpages_internal.h"

const char root_pages_serving[] = "serving pages on http://127.0.0.1:";

static const char NOT_STARTED[] = "its driver did not start";
static const char NO_LISTENER[] = "cannot listen on the port of PAGE_PORT";
static const char NOT_OWNED[] = "no owner is set";
static const char NO_ROOM[] = "its room is missing, too small or not aligned";

static void root_pages_say(void *context, bool error, core_str_t text) {
    const root_crew *crew = context;
    core_buf_t line;
    root_line_open(crew, &line);
    core_buf_put_str(&line, text);
    root_line_say(crew, &line, error);
}

static webhead_site root_pages_site(const root_memory *memory) {
    const root_pages *pages = &memory->pages;
    return (webhead_site){.origin = pages->origin,
                          .token = {memory->access.edge.issuer, pages->audience},
                          .viewer = pages->viewer.len > 0 ? &pages->viewer : NULL};
}

static pageserve_config root_pages_config(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    root_memory *memory = crew->memory;
    const root_club_page *page = memory->pages.page;
    return (pageserve_config){.host = &memory->host,
                              .listener = crew->world->pages_listener,
                              .mono = crew->world->mono,
                              .wall = crew->world->wall,
                              .signin = {.site = root_pages_site(memory),
                                         .context = memory,
                                         .keys = signin_keys},
                              .asks = page->asks,
                              .presses = memory->pages.press != 0 ? page->presses : (pageserve_presses){0},
                              .sink = {.context = &memory->crew, .say = root_pages_say},
                              .shell = page->shell,
                              .files = page->files,
                              .file_count = page->file_count,
                              .files_mark = page->files_mark,
                              .base_offset_s = page->base_offset_s};
}

static bool root_pages_serve(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    const pageserve_config config = root_pages_config(crew, signin_keys);
    return pageserve_init(&crew->memory->pages.server, &config);
}

static void root_pages_tell(const root_memory *memory) {
    const root_pages *pages = &memory->pages;
    const root_page_facts facts = {.ports = &pages->ports, .links = pages->links, .link_count = pages->link_count, .note = pages->note,
                                   .off = pages->off, .press = pages->press, .room_bytes = pages->page->room_given};
    if (pages->page->told != NULL) pages->page->told(pages->page->asks.context, &facts);
}

static bool root_pages_room_holds(const root_club_page *page) {
    const uintptr_t place = (uintptr_t)page->asks.context;
    if (page->room_bytes == 0) return true;
    return place != 0 && page->room_align != 0 && place % page->room_align == 0 && page->room_given >= page->room_bytes;
}

void root_pages_start(const root_crew *crew, const signin_store *(*signin_keys)(void *context)) {
    root_memory *memory = crew->memory;
    root_pages *pages = &memory->pages;
    if (!pages->planned) return;
    memory->crew = *crew;
    if (!root_pages_room_holds(pages->page)) {
        root_pages_say_off(crew, NO_ROOM);
        return;
    }
    pages->served = root_pages_serve(crew, signin_keys);
    if (!pages->served) {
        root_pages_say_off(crew, NOT_STARTED);
        return;
    }
    pages->ports = root_pages_ports(memory, crew->world);
    root_pages_tell(memory);
}

static void root_pages_wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

static void root_pages_shut(const root_crew *crew, const char *cause) {
    root_pages *pages = &crew->memory->pages;
    root_pages_wipe(&pages->server, sizeof pages->server);
    root_pages_say_off(crew, cause);
}

void root_pages_open(const root_crew *crew) {
    root_pages *pages = &crew->memory->pages;
    uint16_t port = pages->port;
    core_buf_t line;
    if (!pages->served) return;
    if (pages->page->owned == NULL || !pages->page->owned(pages->page->asks.context)) {
        root_pages_shut(crew, NOT_OWNED);
        return;
    }
    pages->listening = pageserve_listen(&pages->server, &port);
    if (!pages->listening) {
        root_pages_shut(crew, NO_LISTENER);
        return;
    }
    if (!core_buf_init(&line, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&line, root_pages_serving);
    core_buf_put_u64(&line, port);
    root_line_put(&line, "/");
    root_line_say(crew, &line, false);
}

void root_pages_end(const root_crew *crew) {
    root_pages *pages = &crew->memory->pages;
    if (pages->listening) (void)plis_close(crew->world->pages_listener);
    pages->listening = false;
    root_pages_wipe(&pages->server, sizeof pages->server);
}
