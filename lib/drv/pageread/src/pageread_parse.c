#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/pageread/src/pageread_internal.h"

typedef struct pageread_cursor {
    const unsigned char *next;
    size_t left;
    bool broken;
} pageread_cursor;

static core_str_t pageread_cut(pageread_cursor *cursor, size_t len) {
    if (len > cursor->left) {
        cursor->broken = true;
        cursor->left = 0u;
        return (core_str_t){NULL, 0u};
    }
    core_str_t part = {(const char *)cursor->next, len};
    cursor->next += len;
    cursor->left -= len;
    return part;
}

static uint8_t pageread_byte(pageread_cursor *cursor) {
    core_str_t one = pageread_cut(cursor, 1u);
    return one.len == 1u ? (uint8_t)one.ptr[0] : 0u;
}

static bool pageread_plain(core_str_t text) {
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (core_ascii_control(byte)) {
            return false;
        }
    }
    return true;
}

bool pageread_role_of(uint8_t byte, pagetree_role *role) {
    static const pagetree_role roles[PAGETREE_ROLE_COUNT] = {
        PAGETREE_ROLE_ENTRY,  PAGETREE_ROLE_PASSWORD, PAGETREE_ROLE_BUTTON, PAGETREE_ROLE_LINK,
        PAGETREE_ROLE_CHECK,  PAGETREE_ROLE_RADIO,    PAGETREE_ROLE_COMBO,  PAGETREE_ROLE_OPTION,
        PAGETREE_ROLE_HEADING, PAGETREE_ROLE_TEXT,    PAGETREE_ROLE_IMAGE,  PAGETREE_ROLE_FRAME,
        PAGETREE_ROLE_ALERT,  PAGETREE_ROLE_OTHER,    PAGETREE_ROLE_DIALOG};
    *role = PAGETREE_ROLE_OTHER;
    if (byte >= PAGETREE_ROLE_COUNT) {
        return false;
    }
    *role = roles[byte];
    return true;
}

static void pageread_read_items(core_str_t bytes, pageread_request *request, bool *broken) {
    pageread_cursor cursor = {(const unsigned char *)bytes.ptr, bytes.len, false};
    while (cursor.left > 0u && request->item_count < PAGEREAD_ITEMS_MOST) {
        pagetree_role role;
        bool known = pageread_role_of(pageread_byte(&cursor), &role);
        core_str_t name = pageread_cut(&cursor, pageread_byte(&cursor));
        cursor.broken = cursor.broken || !known || name.len == 0u;
        request->items[request->item_count] = (pageread_item){role, name};
        request->item_count++;
    }
    *broken = *broken || cursor.broken || cursor.left > 0u;
}

static void pageread_read_frames(core_str_t bytes, pageread_request *request, bool *broken) {
    pageread_cursor cursor = {(const unsigned char *)bytes.ptr, bytes.len, false};
    while (cursor.left > 0u && request->frames.count < PAGEREAD_FRAMES_MOST) {
        core_str_t host = pageread_cut(&cursor, pageread_byte(&cursor));
        cursor.broken = cursor.broken || host.len == 0u;
        request->frames.hosts[request->frames.count] = host;
        request->frames.count++;
    }
    *broken = *broken || cursor.broken || cursor.left > 0u;
}

static bool pageread_split(const pageread_question *question, pageread_request *request) {
    const pageread_wanted *fixed = &request->fixed;
    pageread_cursor cursor = {question->bytes + PAGEREAD_WANTED_BYTES, question->len - PAGEREAD_WANTED_BYTES, false};
    request->name = pageread_cut(&cursor, fixed->name_len);
    request->host = pageread_cut(&cursor, fixed->host_len);
    request->path = pageread_cut(&cursor, fixed->path_len);
    request->mark = pageread_cut(&cursor, fixed->mark_len);
    request->link_host = pageread_cut(&cursor, fixed->link_host_len);
    request->link_path = pageread_cut(&cursor, fixed->link_path_len);
    core_str_t items = pageread_cut(&cursor, fixed->items_len);
    core_str_t frames = pageread_cut(&cursor, fixed->frames_len);
    bool broken = cursor.broken || cursor.left > 0u;
    pageread_read_items(items, request, &broken);
    pageread_read_frames(frames, request, &broken);
    return !broken;
}

static bool pageread_role_fits(const pageread_wanted *fixed) {
    uint8_t role = fixed->role;
    switch (fixed->kind) {
    case PAGEREAD_KIND_SCREEN: return fixed->mark_role < PAGETREE_ROLE_COUNT;
    case PAGEREAD_KIND_LOCATE: return role < PAGETREE_ROLE_COUNT && role != PAGETREE_ROLE_PASSWORD;
    case PAGEREAD_KIND_READY:
    case PAGEREAD_KIND_EQUAL: return role == PAGETREE_ROLE_ENTRY || role == PAGETREE_ROLE_COMBO;
    case PAGEREAD_KIND_CHECKED:
        return role == PAGETREE_ROLE_CHECK || role == PAGETREE_ROLE_RADIO || role == PAGETREE_ROLE_OPTION;
    default: return false;
    }
}

bool pageread_on_start_page(const pageread_request *request) {
    return (request->fixed.flags & PAGEREAD_FLAG_START_PAGE) != 0u;
}

static bool pageread_address_fits(const pageread_request *request) {
    if (pageread_on_start_page(request)) {
        return request->host.len == 0u && request->path.len == 0u && request->link_host.len > 0u;
    }
    return request->host.len > 0u && request->path.len > 0u && request->path.ptr[0] == '/';
}

static bool pageread_names_fit(const pageread_request *request) {
    bool screen = request->fixed.kind == PAGEREAD_KIND_SCREEN;
    core_str_t needed = screen ? request->mark : request->name;
    bool link = (request->link_host.len > 0u) == (request->link_path.len > 0u);
    return needed.len > 0u && pageread_address_fits(request) && link && pageread_plain(request->name);
}

static bool pageread_flags_fit(const pageread_wanted *fixed) {
    bool link = fixed->kind == PAGEREAD_KIND_LOCATE && fixed->role == PAGETREE_ROLE_LINK;
    return ((fixed->flags & PAGEREAD_FLAG_FOCUSED) == 0u || fixed->kind == PAGEREAD_KIND_EQUAL) &&
           ((fixed->flags & PAGEREAD_FLAG_START_PAGE) == 0u || link);
}

static bool pageread_lengths_fit(const pageread_wanted *fixed) {
    return fixed->name_len <= PAGEREAD_NAME_MOST && fixed->text_len <= PAGETREE_TEXT_MAX &&
           fixed->at_x < PAGETREE_SCREEN_WIDTH && fixed->at_y < PAGETREE_SCREEN_HEIGHT;
}

bool pageread_parse(const pageread_question *question, pageread_request *request) {
    memset(request, 0, sizeof *request);
    if (question->len < PAGEREAD_WANTED_BYTES || question->len > PAGEREAD_WANTED_MOST) {
        return false;
    }
    memcpy(&request->fixed, question->bytes, sizeof request->fixed);
    return pageread_split(question, request) && pageread_role_fits(&request->fixed) &&
           pageread_names_fit(request) && pageread_lengths_fit(&request->fixed) &&
           pageread_flags_fit(&request->fixed);
}

uint64_t pageread_number_of(const pageread_question *question) {
    uint64_t request_num = 0u;
    if (question->len >= sizeof request_num) {
        memcpy(&request_num, question->bytes, sizeof request_num);
    }
    return request_num;
}
