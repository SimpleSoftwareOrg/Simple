#include <string.h>

#include "lib/view/mockup/src/mockup_internal.h"

enum { VARIANT_BYTES = sizeof "1/" - 1 };

static const core_str_t read_none = {0};

static bool read_is_screen(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        char sign = name.ptr[index];
        unsigned char byte = (unsigned char)sign;
        bool plain = sign == '-' || sign == '.' || (byte >= '0' && byte <= '9');
        if (!plain && !mockup_sound((core_str_t){.ptr = &sign, .len = 1}, 1)) return false;
    }
    return name.len > 0 && name.len <= MOCKUP_SCREEN_MAX;
}

static bool read_page_name(core_str_t name, uint32_t *variant, core_str_t *screen) {
    static const char tail[] = ".jsonl";
    size_t frame = VARIANT_BYTES + sizeof tail - 1;
    unsigned char first;
    if (name.len <= frame || name.ptr[1] != '/') return false;
    first = (unsigned char)name.ptr[0];
    if (first < '1' || first > '0' + MOCKUP_VARIANTS_MAX) return false;
    if (!mockup_is((core_str_t){.ptr = name.ptr + name.len - sizeof tail + 1, .len = sizeof tail - 1}, tail)) return false;
    *variant = (uint32_t)(first - '1');
    *screen = (core_str_t){.ptr = name.ptr + VARIANT_BYTES, .len = name.len - frame};
    return read_is_screen(*screen);
}

static bool read_add_screen(mockup_set *set, mockup_work *work, core_str_t name) {
    char copy[MOCKUP_SCREEN_MAX + 4] = {0};
    uint32_t place = set->screen_count;
    if (mockup_screen(set, name) != MOCKUP_STAYS) return true;
    if (set->screen_count == MOCKUP_SCREENS_MAX) return mockup_refuse(work, read_none, "is screen 9, and 8 is the most");
    memcpy(copy, name.ptr, name.len);
    while (place > 0 && strcmp(set->screens[place - 1], copy) > 0) {
        memcpy(set->screens[place], set->screens[place - 1], sizeof copy);
        place--;
    }
    memcpy(set->screens[place], copy, sizeof copy);
    set->screen_count++;
    return true;
}

static bool read_names(mockup_set *set, const mockup_files *files, mockup_work *work) {
    for (uint32_t index = 0; index < files->count; index++) {
        uint32_t variant = 0;
        core_str_t screen;
        work->file = files->rows[index].name;
        if (mockup_is(work->file, "about.json")) continue;
        if (!read_page_name(work->file, &variant, &screen)) return mockup_refuse(work, read_none, "is not about.json and not VARIANT/PAGE.jsonl");
        if (!read_add_screen(set, work, screen)) return false;
        if (variant >= set->variant_count) set->variant_count = variant + 1;
    }
    return true;
}

static bool read_take_pages(mockup_set *set, const mockup_files *files, mockup_work *work) {
    for (uint32_t index = 0; index < files->count; index++) {
        uint32_t variant = 0;
        core_str_t screen;
        core_str_t *page;
        work->file = files->rows[index].name;
        if (!read_page_name(work->file, &variant, &screen)) continue;
        page = &set->pages[variant][mockup_screen(set, screen)];
        if (page->ptr != NULL) return mockup_refuse(work, read_none, "is given twice");
        if (files->rows[index].text.len == 0) return mockup_refuse(work, read_none, "is empty");
        *page = files->rows[index].text;
    }
    return true;
}

static void read_name_page(const mockup_set *set, mockup_work *work, uint32_t screen) {
    core_buf_t name;
    if (!core_buf_init(&name, work->room->file_bytes, sizeof work->room->file_bytes)) return;
    core_buf_put_u64(&name, work->variant);
    core_buf_put_char(&name, '/');
    core_buf_put_str(&name, mockup_str(set->screens[screen]));
    core_buf_put_str(&name, mockup_str(".jsonl"));
    work->file = core_buf_str(&name);
    work->screen = mockup_str(set->screens[screen]);
    work->part = read_none;
}

static bool read_starts(mockup_work *work, const mockup_set *set, uint32_t screen, bool *found) {
    const mockup_page *page = &work->room->page;
    for (uint32_t index = 0; index < set->jump_count; index++) {
        const mockup_jump *jump = &set->jumps[index];
        uint32_t node = mockup_find(page, mockup_str(jump->part));
        if (jump->screen != screen || node == page->node_count) continue;
        work->part = page->nodes[node].name;
        if (!mockup_can_act(&page->nodes[node])) return mockup_refuse(work, read_none, "has no action, but a tap starts here");
        found[index] = true;
    }
    return true;
}

static bool read_data(mockup_work *work) {
    mockup_room *room = work->room;
    const mockup_page *page = &room->page;
    for (uint32_t index = 0; index < page->data_count; index++) {
        const mockup_datum *datum = &page->data[index];
        if (!core_buf_init(&room->json, room->json_bytes, sizeof room->json_bytes)) return false;
        if (!json_write(&room->json, datum->json) || core_buf_len(&room->json) > MOCKUP_DRAWN_MAX) {
            return mockup_refuse(work, datum->name, "has more than 57344 bytes when it is drawn");
        }
    }
    return true;
}

static bool read_page(mockup_set *set, mockup_work *work, uint32_t screen, bool *found) {
    const mockup_page *page = &work->room->page;
    core_str_t text = set->pages[work->variant - 1][screen];
    if (text.ptr == NULL) return mockup_refuse(work, read_none, "is missing: every variant has every screen");
    if (!mockup_load(work, text) || !mockup_link(work)) return false;
    for (uint32_t index = 0; index < page->node_count; index++) {
        if (!mockup_put_node(work, index)) return false;
    }
    work->part = read_none;
    if (work->bytes > MOCKUP_DRAWN_MAX) return mockup_refuse(work, read_none, "has more than 57344 bytes of parts when it is drawn");
    if (!read_data(work)) return false;
    set->parts[work->variant - 1][screen] = page->node_count;
    set->bytes[work->variant - 1][screen] = work->bytes;
    return read_starts(work, set, screen, found);
}

static bool read_pages(mockup_set *set, mockup_work *work) {
    bool found[MOCKUP_TAPS_MAX] = {false};
    for (uint32_t place = 0; place < set->variant_count * set->screen_count; place++) {
        uint32_t screen = place % set->screen_count;
        work->variant = place / set->screen_count + 1;
        work->bytes = 0;
        read_name_page(set, work, screen);
        if (!read_page(set, work, screen, found)) return false;
    }
    work->file = mockup_str("about.json");
    work->part = read_none;
    for (uint32_t index = 0; index < set->jump_count; index++) {
        if (!found[index]) return mockup_refuse(work, mockup_str(set->jumps[index].part), "is in no variant of its screen, but a tap starts there");
    }
    return true;
}

static core_str_t read_about(const mockup_files *files) {
    for (uint32_t index = 0; index < files->count; index++) {
        if (mockup_is(files->rows[index].name, "about.json")) return files->rows[index].text;
    }
    return read_none;
}

bool mockup_read(mockup_set *set, const mockup_files *files, mockup_room *room, core_buf_t *fault) {
    mockup_work work = {.room = room, .fault = fault, .file = mockup_str("the mockup")};
    memset(set, 0, sizeof *set);
    core_buf_truncate(fault, 0);
    if (files->count > MOCKUP_FILES_MAX) return mockup_refuse(&work, read_none, "has more than 25 files");
    if (!read_names(set, files, &work)) return false;
    work.file = mockup_str("the mockup");
    if (set->screen_count == 0) return mockup_refuse(&work, read_none, "has no page");
    if (!read_take_pages(set, files, &work)) return false;
    return mockup_read_about(set, &work, read_about(files)) && read_pages(set, &work);
}
