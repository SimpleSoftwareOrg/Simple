#include "systems/screens/book/screens_ask/tests/screens_ask_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "lib/mod/screenbook/screenbook.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/view/rows/rows.h"
#include "systems/screens/book/screens_ask/screens_ask.h"
#include "systems/screens/book/screens_people/screens_people.h"
#include "systems/screens/foreign/screens_foreign.h"

enum { AREA_BYTES = 8388608, JOURNAL_BYTES = 33554432, SENT_BYTES = CALL_REQUEST_BYTES + CALL_ARGS_MAX + 16, PEOPLE_ROOM = 256 };
enum { BENCH_SYSTEM = 9, BENCH_SLOT = 1, BENCH_CONN = 77 };

static const int64_t screens_bench_time_us = 1798500000000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static screens_ask_scratch scratch;
static char rendered[ROWS_TEXT_MAX + 1];
static screenbook_book book_state;
static screens_people_state people_state;
static evtest_kit kit;
static bool last_failed;

static const ev_instance instances[] = {
    {.module = &screenbook_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &screens_ask_module},
};
static const ev_instance shared[] = {{.module = &screens_people_module, .state = &people_state, .state_bytes = sizeof people_state}};
static const ev_subsystem subsystem = {.name = "book", .catalog = &screens_catalog, .instances = instances, .instance_count = 2};
static const ev_kind_ref inputs[] = {{SCREENS_CALL_ASKED, &call_asked_entry}};

static bool screens_bench_open(void) {
    evtest_config config = {.system_name = "screens", .subsystem = &subsystem, .foreign = &screens_foreign, .shared = shared,
                            .shared_count = 1, .module = "book.ask", .area = area, .area_bytes = sizeof area, .scratch = &scratch,
                            .scratch_bytes = sizeof scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs, .input_count = 1};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static bool fold(uint16_t kind, const void *payload, size_t bytes) {
    evtest_event event = {.kind = kind, .len = testfit_u32(bytes), .payload = payload, .time_us = screens_bench_time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

static bool person(uint32_t number, const char *name, const char *email) {
    static unsigned char payload[PEOPLE_ROOM];
    people_added added = {.person = number, .name_bytes = testfit_u16(strlen(name)), .email_bytes = testfit_u16(strlen(email))};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    return fold(SCREENS_FOREIGN_PEOPLE_ADDED, payload, sizeof added + added.name_bytes + added.email_bytes);
}

static bool people(void) {
    static const char emails[] = "owner@example.comother@example.com";
    static unsigned char payload[PEOPLE_ROOM];
    people_owners_seeded seeded = {.count = 2, .email_1_bytes = 17, .email_2_bytes = 17};
    memcpy(payload, &seeded, sizeof seeded);
    memcpy(payload + sizeof seeded, emails, sizeof emails - 1);
    return person(BENCH_OWNER, "Olga Example", "owner@example.com") && person(BENCH_STAFF, "Sam Example", "staff@example.com") &&
           person(BENCH_OTHER_OWNER, "Oto Example", "other@example.com") &&
           fold(SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED, payload, sizeof seeded + sizeof emails - 1);
}

bool screens_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = screens_bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    return evtest_kit_refold(&kit) == EVTEST_OK && people();
}

const screenbook_book *screens_bench_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, screenbook_state_name, &bytes);
}

evtest_rc screens_bench_raw(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = SCREENS_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent, .time_us = screens_bench_time_us,
                          .stored = true};
    if (tail_bytes > CALL_ARGS_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc screens_bench_send(const screens_bench_call *call) {
    uint32_t length = testfit_u32(strlen(call->arguments));
    const call_request request = {.ticket = {.conn = call->conn, .person = call->person, .tool = call->tool, .caller = call->caller},
                                  .starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = length};
    return screens_bench_raw(&request, call->arguments, length);
}

uint32_t screens_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

const char *screens_bench_reply(bool *failed) {
    const unsigned char *payload = NULL;
    ev_head head;
    call_reply fixed;
    core_buf_t buffer;
    uint32_t last = screens_bench_outputs();
    if (last == 0u || !evtest_output(&kit.bench, last - 1u, &head, &payload) || head.kind != SCREENS_CALL_REPLY) return NULL;
    memcpy(&fixed, payload, sizeof fixed);
    if (!core_buf_init(&buffer, rendered, sizeof rendered)) return NULL;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return NULL;
    size_t length = core_buf_str(&buffer).len;
    if (length == 0 || rendered[length - 1] != '\n') return NULL;
    rendered[length - 1] = 0;
    *failed = fixed.is_error != 0u;
    return rendered;
}

static const char *asked(const screens_bench_call *call) {
    last_failed = true;
    if (screens_bench_send(call) != EVTEST_OK) return NULL;
    const char *reply = screens_bench_reply(&last_failed);
    return evtest_kit_fold_outputs(&kit) == EVTEST_OK ? reply : NULL;
}

const char *screens_bench_ask_as(uint32_t person_number, uint16_t tool, const char *arguments) {
    const screens_bench_call call = {.conn = BENCH_CONN, .person = person_number, .tool = tool, .caller = CALL_CALLER_PERSON, .arguments = arguments};
    return asked(&call);
}

const char *screens_bench_ask(uint16_t tool, const char *arguments) {
    return screens_bench_ask_as(BENCH_OWNER, tool, arguments);
}

const char *screens_bench_press(uint16_t tool, const char *arguments) {
    const screens_bench_call call = {.conn = ((uint64_t)PRESS_CONN_MARK << PRESS_CONN_MARK_BIT) | BENCH_CONN, .person = BENCH_OWNER, .tool = tool,
                             .caller = CALL_CALLER_PERSON, .arguments = arguments};
    return asked(&call);
}

bool screens_bench_failed(void) {
    return last_failed;
}

uint32_t screens_bench_current(uint8_t kind, const char *name) {
    const screenbook_name asked_name = {.name = core_str_from_cstr(name), .whose = SCREENBOOK_THE_CLUB, .kind = kind};
    screenbook_found found;
    return screenbook_now(screens_bench_book(), &asked_name, &found) ? found.number : 0u;
}

bool screens_bench_says(const char *reply, const char *words) {
    return reply != NULL && strstr(reply, words) != NULL;
}

bool screens_bench_done(uint16_t tool, const char *arguments, const char *words) {
    return screens_bench_says(screens_bench_ask(tool, arguments), words) && !last_failed;
}

bool screens_bench_refused(uint16_t tool, const char *arguments, const char *words) {
    return screens_bench_says(screens_bench_ask(tool, arguments), words) && last_failed && screens_bench_outputs() == 1u;
}
