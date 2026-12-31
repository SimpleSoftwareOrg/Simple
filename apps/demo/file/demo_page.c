#include "apps/demo/file/demo_page.h"

#include <string.h>

static const unsigned char SHELL[] = "<!doctype html><title>demo</title><script src=/files/000000000000/demo.js></script>";
static const unsigned char SCRIPT[] = "document.title = 'demo page';";
static const pageserve_file files[] = {{.name = "demo.js", .type = "text/javascript; charset=utf-8", .bytes = SCRIPT, .len = sizeof SCRIPT - 1u}};

static pageserve_person nobody(void *context, core_str_t email) {
    (void)context;
    (void)email;
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

static bool begin_nothing(void *context, const pageserve_ask *ask) {
    (void)context;
    (void)ask;
    return false;
}

static pageserve_step no_step(void *context, core_buf_t *lines) {
    (void)context;
    (void)lines;
    return PAGESERVE_FAILED;
}

static void drop_nothing(void *context) {
    (void)context;
}

static core_str_t name_of(void *context) {
    (void)context;
    return core_str_from_cstr("page");
}

static void told_nothing(void *context, const root_page_facts *facts) {
    (void)context;
    (void)facts;
}

static bool is_owned(void *context) {
    (void)context;
    return true;
}

static bool room_is_new(void *context, char *problem, uint32_t capacity) {
    static const char OLD[] = "the room of the page is not new";
    demo_page_room *room = context;
    if (!room->taken) {
        room->taken = true;
        return true;
    }
    if (sizeof OLD <= capacity) memcpy(problem, OLD, sizeof OLD);
    return false;
}

static uint8_t no_need(core_str_t name) {
    (void)name;
    return ROOT_PAGE_NEED_NONE;
}

static const pageserve_asks_ops demo_asks_ops = {
    .person = nobody, .begin = begin_nothing, .step = no_step, .drop = drop_nothing, .page_name = name_of};

const root_club_page demo_page = {
    .asks = {.ops = &demo_asks_ops},
    .told = told_nothing,
    .owned = is_owned,
    .need_of = no_need,
    .check = room_is_new,
    .room_bytes = sizeof(demo_page_room),
    .room_align = _Alignof(demo_page_room),
    .shell = {.bytes = SHELL, .len = sizeof SHELL - 1u},
    .files = files,
    .file_count = sizeof files / sizeof files[0],
    .files_mark = "000000000000",
};
