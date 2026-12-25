#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

enum { SEND_HALF = 4, SEND_LOW = 15 };

static core_str_t send_text(const char *bytes) {
    return core_str_from_cstr(bytes);
}

static bool send_parts(blockpage_work *work) {
    blockpage *build = work->build;
    core_str_t own = core_buf_str(&work->parts);
    if (own.len >= BLOCKPAGE_BUFFER_BYTES - core_buf_len(&build->parts)) return false;
    core_buf_put_str(&build->parts, own);
    return true;
}

static bool send_stamp(blockpage *build) {
    static const char letters[] = "0123456789abcdef";
    uint8_t sum[SHA256_BYTES];
    core_str_t parts = core_buf_str(&build->parts);
    if (!sha256_of(parts.ptr, parts.len, sum)) return false;
    for (size_t index = 0; index < BLOCKPAGE_STAMP; index++) {
        uint8_t both = sum[index / 2];
        build->stamp[index] = letters[index % 2 == 0 ? both >> SEND_HALF : both & SEND_LOW];
    }
    return true;
}

static bool send_beside(const blockpage *build) {
    screenframe_room room = {.components = build->room.components, .values = build->room.values, .bytes = build->room.bytes};
    screenframe_held held = {0};
    room.weight.kept = build->room.kept;
    for (uint32_t index = 0; index < build->page.surface_count; index++) {
        held.components += build->page.held[index].components;
        held.values += build->page.held[index].values;
        held.bytes += build->page.held[index].bytes;
        held.kept += build->page.held[index].kept;
    }
    return screenframe_room_beside(&room, &held);
}

static screenframe_how send_how(const blockpage *build, bool beside) {
    const blockpage_page *page = &build->page;
    uint32_t top = page->surface_count;
    core_str_t stamp = {.ptr = build->stamp, .len = BLOCKPAGE_STAMP};
    if (top > 0 && page->same == top && core_str_eq(page->stamp, stamp)) return SCREENFRAME_STAY;
    if (top > 0 && page->parent == top && top < BLOCKPAGE_SURFACES && beside) return SCREENFRAME_OVER;
    return SCREENFRAME_NEW;
}

static bool send_surface(blockpage *build) {
    core_buf_t name;
    const blockpage_page *page = &build->page;
    if (!core_buf_init(&name, build->surface, sizeof build->surface)) return false;
    if (build->how != SCREENFRAME_STAY) return screenframe_surface_next(&name, page->surfaces, page->surface_count);
    core_buf_put_str(&name, page->surfaces[page->surface_count - 1]);
    return !core_buf_overflow(&name);
}

static void send_member(blockpage_work *work, core_str_t name, core_str_t value) {
    if (value.len == 0 || work->member_count == SCREENFRAME_MEMBERS_MAX) return;
    work->members[work->member_count] = (screenframe_member){.name = name, .value = value};
    work->member_count++;
}

static void send_members(blockpage_work *work) {
    const blockpage *build = work->build;
    send_member(work, send_text("_"), work->top);
    if (build->how != SCREENFRAME_STAY) {
        send_member(work, send_text("nav"), work->route);
        send_member(work, send_text(screendoc_answers), send_text("[]"));
    }
    for (uint32_t index = 0; !build->has_body && index < build->count; index++) {
        const blockpage_piece *piece = &build->pieces[index];
        send_member(work, (core_str_t){.ptr = piece->key, .len = piece->key_bytes}, piece->value);
    }
    for (uint32_t index = 0; index < build->body_members; index++) send_member(work, build->body[index].name, build->body[index].value);
}

static bool send_message(blockpage_work *work, bool beside, core_buf_t *lines) {
    const blockpage *build = work->build;
    const blockpage_page *page = &build->page;
    core_str_t parts = core_buf_str(&build->parts);
    screenframe_message message = {.surface = send_text(build->surface), .members = work->members, .member_count = work->member_count, .how = build->how};
    message.parts = (core_str_t){.ptr = parts.ptr + 1, .len = parts.len - 1};
    message.drop_first = !beside;
    if (build->how == SCREENFRAME_NEW) message.drop_count = page->surface_count;
    for (uint32_t index = 0; index < message.drop_count; index++) message.drops[index] = page->surfaces[index];
    return screenframe_message_write(lines, &message) && core_buf_len(lines) <= BLOCKPAGE_TEXT_BYTES;
}

bool blockpage_send(blockpage_work *work, const blockpage_cost *sum, core_buf_t *lines) {
    blockpage *build = work->build;
    size_t before = core_buf_len(&build->parts);
    const uint64_t *cost = sum->cost;
    build->room = (screenframe_held){.components = cost[BLOCKPAGE_COMPONENTS], .values = cost[BLOCKPAGE_VALUES]};
    build->room.bytes = cost[BLOCKPAGE_BYTES];
    build->room.kept = cost[BLOCKPAGE_KEPT];
    bool beside = send_beside(build);
    bool good = send_parts(work) && send_stamp(build);
    if (good) build->how = send_how(build, beside) & UINT8_MAX;
    good = good && send_surface(build);
    if (good) send_members(work);
    good = good && send_message(work, beside, lines);
    core_buf_truncate(&build->parts, before);
    if (!good) core_buf_truncate(lines, 0);
    return good;
}
