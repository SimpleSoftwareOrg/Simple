#include "lib/view/pagelook/pagelook.h"

#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/view/pagelook/src/pagelook_internal.h"

enum { LOOK_IDLE = 0, LOOK_PLAN, LOOK_READ, LOOK_WRITE };

static const char look_surface[] = "page";

void pagelook_start(pagelook *look, void *bytes, size_t capacity) {
    if (look == NULL) return;
    *look = (pagelook){0};
    if (bytes == NULL || !core_arena_init(&look->arena, bytes, capacity)) return;
    look->bytes = bytes;
    look->capacity = capacity;
}

bool pagelook_open(pagelook *look, void *bytes, size_t capacity) {
    if (look == NULL) return false;
    pagelook_start(look, bytes, capacity);
    return look->bytes != NULL;
}

void pagelook_drop(pagelook *look) {
    if (look == NULL || look->phase == LOOK_IDLE) return;
    unsigned char *bytes = look->bytes;
    size_t capacity = look->capacity;
    memset(bytes, 0, capacity);
    memset(look, 0, sizeof *look);
    pagelook_start(look, bytes, capacity);
}

static bool look_page_whole(const pagelook_page *page) {
    if (page->screen.len == 0) return false;
    return page->document.len == 0 || (page->rules != NULL && page->words != NULL);
}

static bool look_ask_whole(const pagelook_ask *ask) {
    return ask->route.len > 0 && ask->title.len > 0 && ask->person.len > 0;
}

bool pagelook_begin(pagelook *look, const pagelook_page *page, const pagelook_ask *ask, const pagelook_asks *asks) {
    if (look == NULL) return false;
    pagelook_drop(look);
    if (look->bytes == NULL || page == NULL || ask == NULL || asks == NULL) return false;
    if (asks->ops == NULL || asks->ops->read == NULL || !look_page_whole(page) || !look_ask_whole(ask)) return false;
    look->page = *page;
    look->ask = *ask;
    look->told.base_offset_s = ask->base_offset_s;
    look->asks = *asks;
    look->phase = LOOK_PLAN;
    return true;
}

static bool look_first_line(const pagelook *look, core_buf_t *lines) {
    json_writer_t writer;
    if (!json_w_init(&writer, lines)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("at"));
    json_w_string(&writer, look->ask.route);
    json_w_key(&writer, core_str_from_cstr("title"));
    json_w_string(&writer, look->ask.title);
    json_w_key(&writer, core_str_from_cstr("how"));
    json_w_string(&writer, core_str_from_cstr("new"));
    json_w_key(&writer, core_str_from_cstr("surface"));
    json_w_string(&writer, core_str_from_cstr(look_surface));
    json_w_end_object(&writer);
    core_buf_put_char(lines, '\n');
    return json_w_done(&writer);
}

static bool look_write(pagelook *look, core_buf_t *lines) {
    core_buf_t drawn;
    const pagelook_page *asked = &look->page;
    screenframe_page page = {.doc = look->doc, .sources = look->sources, .notes = asked->notes, .links = asked->links,
                             .title = look->ask.title, .read_at = look->ask.read_at, .screen = asked->screen,
                             .person = look->ask.person, .owners = asked->owners, .advice = asked->advice, .closed = asked->closed,
                             .shown = look->ask.held ? core_str_from_cstr(look_surface) : (core_str_t){0},
                             .alerts = {.state = SCREENFRAME_NONE}, .next_answered = asked->next_answered,
                             .source_count = look->doc->source_count, .note_count = asked->note_count, .link_count = asked->link_count};
    core_buf_truncate(lines, 0);
    if (!core_buf_init(&drawn, look->lines, sizeof look->lines)) return false;
    if (!screenframe_page_write(&drawn, &page, &look->arena)) return false;
    if (!look_first_line(look, lines)) return false;
    core_buf_put_str(lines, core_buf_str(&drawn));
    return !core_buf_overflow(lines);
}

static pagelook_turn look_turn(pagelook *look, core_buf_t *lines) {
    if (look->phase == LOOK_PLAN && !pagelook_plan(look)) return PAGELOOK_BROKEN;
    if (look->phase == LOOK_READ) pagelook_read_next(look);
    if (look->phase == LOOK_WRITE) return look_write(look, lines) ? PAGELOOK_DONE : PAGELOOK_BROKEN;
    look->phase = look->next < look->doc->source_count ? LOOK_READ : LOOK_WRITE;
    return PAGELOOK_MORE;
}

pagelook_turn pagelook_step(pagelook *look, core_buf_t *lines) {
    if (look == NULL || lines == NULL || look->phase == LOOK_IDLE) return PAGELOOK_BROKEN;
    pagelook_turn turn = look_turn(look, lines);
    if (turn == PAGELOOK_BROKEN) core_buf_truncate(lines, 0);
    if (turn != PAGELOOK_MORE) pagelook_drop(look);
    return turn;
}
