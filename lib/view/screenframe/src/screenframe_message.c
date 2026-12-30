#include "lib/view/screenframe/screenframe.h"
#include "lib/view/screenframe/screenframe_put.h"

enum { MESSAGE_SURFACE_DIGITS = 6, MESSAGE_TEN = 10, MESSAGE_SURFACE_LEAST = sizeof "p1" - 1 };

static uint32_t message_surface_number(core_str_t name) {
    uint32_t number = 0;
    if (name.len < MESSAGE_SURFACE_LEAST || name.len > MESSAGE_SURFACE_DIGITS + 1 || name.ptr[0] != 'p' || name.ptr[1] == '0') return 0;
    for (size_t place = 1; place < name.len; place++) {
        unsigned char digit = (unsigned char)name.ptr[place];
        if (digit < '0' || digit > '9') return 0;
        number = number * MESSAGE_TEN + (uint32_t)digit - '0';
    }
    return number;
}

static bool message_surface_held(const core_str_t *held, uint32_t count, uint32_t number) {
    for (uint32_t index = 0; index < count; index++) {
        if (message_surface_number(held[index]) == number) return true;
    }
    return false;
}

bool screenframe_surface_next(core_buf_t *name, const core_str_t *held, uint32_t count) {
    uint32_t next = 1;
    if (count > SCREENFRAME_SURFACES_MAX || (count > 0 && held == NULL)) return false;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t number = message_surface_number(held[index]);
        if (number == 0) return false;
        if (number >= next) next = number + 1;
    }
    if (next > SCREENFRAME_SURFACE_LAST) {
        next = 1;
        while (message_surface_held(held, count, next)) next++;
    }
    core_buf_put_char(name, 'p');
    core_buf_put_u64(name, next);
    return !core_buf_overflow(name);
}

static bool message_name_sound(core_str_t name) {
    for (size_t place = 0; place < name.len; place++) {
        unsigned char letter = (unsigned char)name.ptr[place];
        if (letter != '_' && !(letter >= 'a' && letter <= 'z') && !(letter >= '0' && letter <= '9')) return false;
    }
    return name.len > 0 && name.len < SCREENFRAME_ROOM_KEY;
}

static bool message_members_sound(const screenframe_message *message) {
    if (message->member_count == 0 || message->member_count > SCREENFRAME_MEMBERS_MAX || message->members == NULL) return false;
    for (uint32_t index = 0; index < message->member_count; index++) {
        if (!message_name_sound(message->members[index].name) || message->members[index].value.len == 0) return false;
        for (uint32_t before = 0; before < index; before++) {
            if (core_str_eq(message->members[before].name, message->members[index].name)) return false;
        }
    }
    return true;
}

static bool message_drops_sound(const screenframe_message *message) {
    if (message->drop_count > SCREENFRAME_DROPS_MAX || (message->how == SCREENFRAME_STAY && message->drop_count > 0)) return false;
    for (uint32_t index = 0; index < message->drop_count; index++) {
        if (message->drops[index].len == 0 || core_str_eq(message->drops[index], message->surface)) return false;
        if (index > 0 && core_str_eq(message->drops[index], message->drops[index - 1])) return false;
    }
    return true;
}

static void message_drops(core_buf_t *lines, const screenframe_message *message) {
    core_str_t none = {0};
    for (uint32_t index = 0; index < message->drop_count; index++) {
        frame_put(lines, "{'version':'1.0','deleteSurface':{'surfaceId':", none);
        frame_put_string(lines, message->drops[index]);
        frame_put(lines, "}}\n", none);
    }
}

static void message_create(core_buf_t *lines, const screenframe_message *message) {
    core_str_t none = {0};
    frame_put(lines, "{'version':'1.0','createSurface':{'surfaceId':'~'", message->surface);
    frame_put(lines, ",'catalogId':'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json','components':[", none);
    core_buf_put_str(lines, message->parts);
    frame_put(lines, "],'dataModel':{", none);
    for (uint32_t index = 0; index < message->member_count; index++) {
        frame_put(lines, index > 0 ? ",'~':" : "'~':", message->members[index].name);
        core_buf_put_str(lines, message->members[index].value);
    }
    frame_put(lines, "}}}\n", none);
}

static void message_refresh(core_buf_t *lines, const screenframe_message *message) {
    core_str_t none = {0};
    for (uint32_t index = 0; index < message->member_count; index++) {
        const screenframe_member *member = &message->members[index];
        if (core_str_eq(member->name, core_str_from_cstr("form"))) continue;
        frame_put(lines, "{'version':'1.0','updateDataModel':{'surfaceId':'~'", message->surface);
        frame_put(lines, ",'path':'/~','value':", member->name);
        core_buf_put_str(lines, member->value);
        frame_put(lines, "}}\n", none);
    }
}

bool screenframe_message_write(core_buf_t *lines, const screenframe_message *message) {
    core_buf_truncate(lines, 0);
    if (message_surface_number(message->surface) == 0 || message->how > SCREENFRAME_STAY) return false;
    if (!message_members_sound(message) || !message_drops_sound(message)) return false;
    if (message->how == SCREENFRAME_STAY) {
        message_refresh(lines, message);
        return !core_buf_overflow(lines) && core_buf_len(lines) > 0;
    }
    if (message->parts.len == 0) return false;
    if (message->drop_first) message_drops(lines, message);
    message_create(lines, message);
    if (!message->drop_first) message_drops(lines, message);
    return !core_buf_overflow(lines);
}
