#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

_Static_assert(BLOCKPAGE_STAMP % CORE_HEX_SIGNS_OF_BYTE == 0, "a stamp is whole bytes");

static core_str_t send_text(const char *bytes) {
    return core_str_from_cstr(bytes);
}

static bool send_parts(blockpage_work *work) {
    core_str_t own = core_buf_str(&work->parts);
    if (own.len >= BLOCKPAGE_BUFFER_BYTES - core_buf_len(&work->build->parts)) return false;
    core_buf_put_str(&work->build->parts, own);
    return true;
}

static bool send_stamp(blockpage *build) {
    uint8_t sum[SHA256_BYTES];
    core_str_t parts = core_buf_str(&build->parts);
    if (!sha256_of(parts.ptr, parts.len, sum)) return false;
    core_hex_write(build->stamp, sum, BLOCKPAGE_STAMP / CORE_HEX_SIGNS_OF_BYTE);
    return true;
}

static bool send_beside(const blockpage *build, uint32_t pages) {
    screenframe_room room = {.components = build->room.components, .values = build->room.values, .bytes = build->room.bytes};
    screenframe_held held = {0};
    room.weight.kept = build->room.kept;
    for (uint32_t index = 0; index < pages; index++) {
        held.components += build->page.held[index].components;
        held.values += build->page.held[index].values;
        held.bytes += build->page.held[index].bytes;
        held.kept += build->page.held[index].kept;
    }
    return screenframe_room_beside(&room, &held);
}

static uint32_t send_below(const blockpage *build) {
    uint32_t top = build->page.surface_count;
    uint32_t below = build->page.parent < BLOCKPAGE_SURFACES ? build->page.parent : 0;
    if (top > 0 && build->page.same == top) below = top - 1;
    return send_beside(build, below) ? below : 0;
}

static screenframe_how send_how(const blockpage *build, uint32_t below) {
    const blockpage_page *page = &build->page;
    uint32_t top = page->surface_count;
    core_str_t stamp = {.ptr = build->stamp, .len = BLOCKPAGE_STAMP};
    if (top > 0 && page->same == top && core_str_eq(page->stamp, stamp)) return SCREENFRAME_STAY;
    return top > 0 && below == top ? SCREENFRAME_OVER : SCREENFRAME_NEW;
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
    send_member(work, send_text("page"), work->facts);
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

static bool send_message(blockpage_work *work, uint32_t below, core_buf_t *lines) {
    const blockpage *build = work->build;
    const blockpage_page *page = &build->page;
    core_str_t parts = core_buf_str(&build->parts);
    screenframe_message message = {.surface = send_text(build->surface), .members = work->members, .member_count = work->member_count, .how = build->how};
    message.parts = (core_str_t){.ptr = parts.ptr + 1, .len = parts.len - 1};
    message.drop_first = !send_beside(build, page->surface_count);
    if (build->how == SCREENFRAME_NEW) message.drop_count = page->surface_count - below;
    for (uint32_t index = 0; index < message.drop_count; index++) message.drops[index] = page->surfaces[below + index];
    return screenframe_message_write(lines, &message) && core_buf_len(lines) <= BLOCKPAGE_TEXT_BYTES;
}

bool blockpage_send(blockpage_work *work, const blockpage_cost *sum, core_buf_t *lines) {
    blockpage *build = work->build;
    size_t before = core_buf_len(&build->parts);
    const uint64_t *cost = sum->cost;
    build->room = (screenframe_held){.components = cost[BLOCKPAGE_COMPONENTS], .values = cost[BLOCKPAGE_VALUES],
                                     .bytes = cost[BLOCKPAGE_BYTES], .kept = cost[BLOCKPAGE_KEPT]};
    uint32_t below = send_below(build);
    bool good = send_parts(work) && send_stamp(build);
    if (good) build->how = core_at_most_u8(send_how(build, below), SCREENFRAME_STAY);
    good = good && send_surface(build);
    if (good) send_members(work);
    good = good && send_message(work, below, lines);
    uint32_t below_index = build->how == SCREENFRAME_STAY ? (build->page.surface_count > 0 ? build->page.surface_count - 1u : BLOCKPAGE_SURFACES) : below;
    good = good && below_index < BLOCKPAGE_SURFACES && core_narrow_u8(below_index, &build->below);
    core_buf_truncate(&build->parts, before);
    if (!good) core_buf_truncate(lines, 0);
    return good;
}
