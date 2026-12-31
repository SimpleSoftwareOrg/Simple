#include "apps/demo/file/demo_probe.h"

#include "apps/demo/app/demo_app.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

static const unsigned char SHELL[] = "<!doctype html><title>probe</title><script src=/files/000000000000/probe.js></script>";
static const unsigned char SCRIPT[] = "document.title = 'probe';";
static const pageserve_file probe_files[] = {{.name = "probe.js", .type = "text/javascript; charset=utf-8", .bytes = SCRIPT, .len = sizeof SCRIPT - 1u}};

static void copy_text(char *into, const char *from, uint32_t size, uint32_t capacity) {
    if (size > capacity) return;
    for (uint32_t index = 0; index < size; index++) into[index] = from[index];
}

static void copy_bytes(void *into, const void *from, size_t size) {
    unsigned char *target = into;
    const unsigned char *source = from;
    for (size_t index = 0; index < size; index++) target[index] = source[index];
}

__attribute__((noinline)) static uintptr_t stack_top(void) {
    uintptr_t marker = 0;
    const uintptr_t *place = &marker;
    uintptr_t address = 0;
    copy_bytes(&address, &place, sizeof address);
    return address;
}

__attribute__((noinline)) static void scan_fresh(uintptr_t *into) {
    uintptr_t top = stack_top() - DEMO_PROBE_SCAN_MARGIN - DEMO_PROBE_WORDS * sizeof *into;
    const volatile uintptr_t *words = NULL;
    copy_bytes(&words, &top, sizeof words);
    for (uint32_t index = 0; index < DEMO_PROBE_WORDS; index++) into[index] = words[index];
}

__attribute__((noinline)) static void leave_marks(void) {
    const unsigned char *mark = SHELL;
    uintptr_t low = stack_top() - DEMO_PROBE_SCAN_MARGIN - DEMO_PROBE_WORDS * sizeof low;
    uintptr_t address = 0;
    volatile uintptr_t *words = NULL;
    copy_bytes(&address, &mark, sizeof address);
    copy_bytes(&words, &low, sizeof words);
    for (uint32_t index = 0; index < DEMO_PROBE_WORDS; index++) words[index] = address;
}

static void record_phase(demo_probe_page_room *room, demo_probe_phase phase) {
    scan_fresh(room->words[phase]);
    room->recorded[phase] = true;
    room->visits[phase]++;
    leave_marks();
}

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
    return core_str_from_cstr("probe");
}

static void told_probe(void *context, const root_page_facts *facts) {
    demo_probe_page_room *room = context;
    (void)facts;
    record_phase(room, DEMO_PROBE_TOLD);
}

static bool owned_probe(void *context) {
    demo_probe_page_room *room = context;
    record_phase(room, DEMO_PROBE_OWNED);
    return true;
}

static bool room_check(void *context, char *problem, uint32_t capacity) {
    static const char OLD[] = "the room of the page is not new";
    demo_probe_page_room *room = context;
    record_phase(room, DEMO_PROBE_SEAT);
    if (!room->taken) {
        room->taken = true;
        return true;
    }
    copy_text(problem, OLD, sizeof OLD, capacity);
    return false;
}

static uint8_t no_need(core_str_t name) {
    (void)name;
    return ROOT_PAGE_NEED_NONE;
}

static void watch_piece(void *room, const evhost *host, int64_t now_us) {
    demo_probe_watch_room *watch_room = room;
    (void)host;
    (void)now_us;
    if (watch_room->visits < DEMO_PROBE_PIECES) scan_fresh(watch_room->words[watch_room->visits]);
    watch_room->visits++;
    leave_marks();
}

static bool watch_next(root_watch_look *look) {
    (void)look;
    return false;
}

bool demo_probe_check(void *context, char *problem, uint32_t capacity) {
    const bool valid = demo_served_check(context, problem, capacity);
    leave_marks();
    return valid;
}

static const pageserve_asks_ops demo_probe_asks_ops = {
    .person = nobody, .begin = begin_nothing, .step = no_step, .drop = drop_nothing, .page_name = name_of};

const root_club_page demo_probe_page = {
    .asks = {.ops = &demo_probe_asks_ops},
    .told = told_probe,
    .owned = owned_probe,
    .need_of = no_need,
    .check = room_check,
    .room_bytes = sizeof(demo_probe_page_room),
    .room_align = _Alignof(demo_probe_page_room),
    .shell = {.bytes = SHELL, .len = sizeof SHELL - 1u},
    .files = probe_files,
    .file_count = sizeof probe_files / sizeof probe_files[0],
    .files_mark = "000000000000",
};

const root_watch_plan demo_probe_watch = {
    .selector = "endpoints.table",
    .state_bytes = sizeof(endpoints_state),
    .room_bytes = sizeof(demo_probe_watch_room),
    .piece = watch_piece,
    .next = watch_next,
};
