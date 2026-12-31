#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootpages/src/rootpages_internal.h"

const char root_pages_off[] = "no page server: ";

static const char NO_SEAT[] = "the program has no place for its driver";

void root_pages_say_off(const root_crew *crew, const char *cause) {
    root_warn_on(crew, root_pages_off, core_str_from_cstr(cause));
}

static core_str_t root_pages_line(const root_memory *memory, const char *name) {
    return secrets_local(&memory->store, core_str_from_cstr(name));
}

static root_pages_lines root_pages_read(const root_memory *memory) {
    return (root_pages_lines){.port = root_pages_line(memory, "PAGE_PORT"),
                              .origin = root_pages_line(memory, "PAGE_ORIGIN"),
                              .audience = root_pages_line(memory, "PAGE_AUDIENCE"),
                              .links = root_pages_line(memory, "PAGE_LINKS"),
                              .note = root_pages_line(memory, "PAGE_NOTE"),
                              .viewer = root_pages_line(memory, "PAGE_VIEWER_CLIENT_ID"),
                              .blocks = root_pages_line(memory, "PAGE_BLOCKS")};
}

static bool root_pages_any(const root_memory *memory, const root_pages_lines *lines) {
    if (lines->port.ptr != NULL || lines->origin.ptr != NULL || lines->audience.ptr != NULL) return true;
    if (lines->links.ptr != NULL || lines->note.ptr != NULL || lines->viewer.ptr != NULL || lines->blocks.ptr != NULL) return true;
    return root_pages_line(memory, "PAGE_OFF").ptr != NULL || root_pages_line(memory, "PAGE_PRESS").ptr != NULL;
}

enum { MAIN_PORT_AT, MEDIA_PORT_AT, HOOKS_PORT_AT, LINE_PORT_AT, KEYS_PORT_AT };
enum { KEYS_ORIGIN_AT, MEDIA_ORIGIN_AT, NAMED_ORIGINS_AT };

static void root_pages_beside(const root_memory *memory, root_pages_around *around) {
    const root_args *args = &memory->args;
    memset(around, 0, sizeof *around);
    around->issuer = memory->access.edge.issuer;
    around->audiences[0] = memory->access.edge.audience;
    around->audiences[1] = root_pages_line(memory, "KEYS_AUDIENCE");
    around->ports[MAIN_PORT_AT] = args->port;
    around->ports[MEDIA_PORT_AT] = args->media_port;
    around->ports[HOOKS_PORT_AT] = args->hooks_port;
    around->ports[LINE_PORT_AT] = args->line_port;
    around->ports[KEYS_PORT_AT] = root_port_named(memory, "KEYS_PORT");
    around->origins[KEYS_ORIGIN_AT] = root_pages_line(memory, "KEYS_ORIGIN");
    around->origins[MEDIA_ORIGIN_AT] = args->media_origin;
    for (uint8_t index = 0; index < args->origin_count && index < ROOT_ORIGINS; index++) {
        around->origins[index + NAMED_ORIGINS_AT] = args->origins[index];
    }
}

static void root_pages_link_left_out(const root_crew *crew, const root_pages_part *part) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, "PAGE_LINKS: the link ");
    if (part->name < ROOT_PAGE_LINKS) {
        root_line_put(&line, root_pages_link_names[part->name]);
    } else {
        core_buf_put_u64(&line, part->place);
    }
    root_line_put(&line, part->needs_origin ? " is left out: it must be https:// and a host, with no path, ? or # after it" : " is left out");
    root_line_say(crew, &line, true);
}

static void root_pages_link_keep(root_pages *pages, const root_pages_part *part) {
    char *room = pages->link_bytes[pages->link_count];
    memcpy(room, part->address.ptr, part->address.len);
    pages->links[pages->link_count] = (root_page_link){.name = core_str_from_cstr(root_pages_link_names[part->name]),
                                                       .address = {.ptr = room, .len = part->address.len},
                                                       .need = part->has_need ? pages->page->need_of(part->need) : ROOT_PAGE_NEED_NONE};
    pages->link_count++;
}

static void root_pages_links_take(const root_crew *crew, core_str_t text) {
    root_pages *pages = &crew->memory->pages;
    root_pages_part part = {.place = 0};
    uint32_t seen = 0;
    while (root_pages_link_next(&text, &seen, &part)) {
        if (part.good && pages->link_count < ROOT_PAGE_LINKS) {
            root_pages_link_keep(pages, &part);
        } else {
            root_pages_link_left_out(crew, &part);
        }
    }
}

static void root_pages_note_take(const root_crew *crew, core_str_t note) {
    root_pages *pages = &crew->memory->pages;
    if (note.ptr == NULL) return;
    if (!root_pages_note_sound(note)) {
        root_warn(crew, "PAGE_NOTE is left out");
        return;
    }
    memcpy(pages->note_bytes, note.ptr, note.len);
    pages->note = (core_str_t){.ptr = pages->note_bytes, .len = note.len};
}

static void root_pages_viewer_take(const root_crew *crew, core_str_t viewer) {
    root_pages *pages = &crew->memory->pages;
    if (viewer.ptr == NULL) return;
    if (!pages->page->viewers ||
        !root_pages_viewer_sound(viewer, root_pages_line(crew->memory, "ACCESS_READER_CLIENT_ID"),
                                 root_pages_line(crew->memory, "ACCESS_DESK_CLIENT_ID"),
                                 root_pages_line(crew->memory, "ACCESS_INBOX_CLIENT_ID"))) {
        root_warn(crew, "PAGE_VIEWER_CLIENT_ID is left out");
        return;
    }
    memcpy(pages->viewer_bytes, viewer.ptr, viewer.len);
    pages->viewer = (core_str_t){.ptr = pages->viewer_bytes, .len = viewer.len};
}

static void root_pages_keep_site(root_pages *pages, const root_pages_lines *lines) {
    memcpy(pages->origin_bytes, lines->origin.ptr, lines->origin.len);
    memcpy(pages->audience_bytes, lines->audience.ptr, lines->audience.len);
    pages->origin = (core_str_t){pages->origin_bytes, lines->origin.len};
    pages->audience = (core_str_t){pages->audience_bytes, lines->audience.len};
}

static const root_club_page *root_pages_choose(const root_crew *crew, const root_club_page *page, core_str_t blocks) {
    root_pages_choice choice = root_pages_chosen(blocks);
    if (choice == ROOT_PAGES_FIRST) return page;
    if (choice == ROOT_PAGES_SWITCHED && page->switched != NULL) return page->switched;
    root_warn(crew, "PAGE_BLOCKS is left out");
    return page;
}

static root_pages_verdict root_pages_judged(const root_memory *memory, const root_pages_lines *lines, const root_club_page *page) {
    root_pages_around around;
    root_pages_verdict verdict;
    root_pages_beside(memory, &around);
    verdict = root_pages_judge(lines, &around);
    if (verdict.problem == NULL && !root_pages_needs_known(lines->links, page->need_of)) verdict.problem = root_pages_need;
    if (verdict.problem == NULL && memory->pages.fitting == NULL) verdict.problem = root_pages_room;
    return verdict;
}

static bool root_pages_switch_read(core_str_t line, root_page_switch_fn reader, uint64_t *bits, char *bad) {
    memset(bad, 0, ROOT_PAGE_SWITCH_BAD_BYTES + 1);
    if (reader == NULL || line.ptr == NULL || line.len == 0) return true;
    bool understood = reader(line, bits, bad, ROOT_PAGE_SWITCH_BAD_BYTES + 1);
    bad[ROOT_PAGE_SWITCH_BAD_BYTES] = '\0';
    return understood;
}

static uint64_t root_pages_off_take(const root_crew *crew, const root_club_page *page) {
    uint64_t bits = 0;
    char bad[ROOT_PAGE_SWITCH_BAD_BYTES + 1];
    core_buf_t line;
    if (root_pages_switch_read(root_pages_line(crew->memory, "PAGE_OFF"), page->read_off, &bits, bad)) return bits;
    if (page->off_note == NULL) {
        root_warn_on(crew, bits == 0 ? "PAGE_OFF is not understood, no known entry is applied: "
                                     : "PAGE_OFF is not understood in full, known entries are kept: ",
                     core_str_from_cstr(bad));
        return bits;
    }
    root_line_open(crew, &line);
    root_line_put(&line, "PAGE_OFF does not know ");
    root_line_put(&line, bad);
    root_line_put(&line, "; ");
    page->off_note(bits, &line);
    root_line_say(crew, &line, true);
    return bits;
}

static uint64_t root_pages_press_take(const root_crew *crew, root_page_switch_fn reader) {
    uint64_t bits = 0;
    char bad[ROOT_PAGE_SWITCH_BAD_BYTES + 1];
    if (root_pages_switch_read(root_pages_line(crew->memory, "PAGE_PRESS"), reader, &bits, bad)) return bits;
    root_warn_on(crew, "PAGE_PRESS is not understood: ", core_str_from_cstr(bad));
    return 0;
}

static void root_pages_switches_take(const root_crew *crew, const root_club_page *page) {
    root_pages *pages = &crew->memory->pages;
    pages->off = root_pages_off_take(crew, page);
    pages->press = root_pages_press_take(crew, page->read_press);
}

void root_pages_take(const root_crew *crew, const root_club_page *page) {
    root_memory *memory = crew->memory;
    root_pages_lines lines = root_pages_read(memory);
    root_pages_verdict verdict;
    memory->pages.fitting = page != NULL && root_club_page_fits(page) ? page : NULL;
    if (page == NULL || !root_pages_any(memory, &lines)) return;
    verdict = root_pages_judged(memory, &lines, page);
    if (verdict.problem != NULL) {
        root_pages_say_off(crew, verdict.problem);
        return;
    }
    memory->pages.page = root_pages_choose(crew, page, lines.blocks);
    memory->pages.port = verdict.port;
    root_pages_keep_site(&memory->pages, &lines);
    root_pages_links_take(crew, lines.links);
    root_pages_note_take(crew, lines.note);
    root_pages_viewer_take(crew, lines.viewer);
    root_pages_switches_take(crew, memory->pages.page);
    memory->pages.planned = true;
}

static drv root_pages_port(const root_crew *crew) {
    root_pages *pages = &crew->memory->pages;
    return pages->served ? pageserve_driver(&pages->server) : root_idle_driver();
}

static bool root_pages_wire_nothing(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static bool root_pages_seatable(const root_driver_spec *drivers, uint8_t count) {
    if (drivers == NULL || count == 0 || count >= DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == ROOT_DRIVER_PAGES) return false;
    }
    return true;
}

static void root_pages_table(root_pages *pages, const root_driver_spec *drivers, uint8_t count) {
    uint8_t socket_slot = 0;
    if (count == 0 || count >= DRVLOOP_DRIVERS || !core_narrow_u8(count - 1u, &socket_slot)) return;
    for (uint8_t index = 0; index < count; index++) {
        pages->table[index] = drivers[index];
        if (drivers[index].slot == socket_slot) pages->table[index].slot = count;
    }
    pages->table[count] = (root_driver_spec){
        .driver_id = ROOT_DRIVER_PAGES, .slot = socket_slot, .port = root_pages_port, .wire = root_pages_wire_nothing};
    pages->table_count = core_at_most_u8(count + 1u, DRVLOOP_DRIVERS);
}

void root_pages_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count) {
    root_pages *pages = &crew->memory->pages;
    if (!pages->planned) return;
    if (root_pages_seatable(drivers, count)) {
        root_pages_table(pages, drivers, count);
        return;
    }
    pages->planned = false;
    root_pages_say_off(crew, NO_SEAT);
}
