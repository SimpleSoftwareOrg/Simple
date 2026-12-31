#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/tests/pagestand.h"
#include "lib/sim/testfit/testfit.h"

enum { PAGESTAND_REQUEST_BYTES = 4096, PAGESTAND_WAIT_MS = 500, PAGESTAND_STEPS = 3 };

pagestand_seen pagestand_book;

const char pagestand_lines[] = "PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n"
                               "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n";

static const unsigned char PAGESTAND_SHELL[] = "<!doctype html><title>Stand</title><script src=/app/000000000000/stand.js></script>";
static const unsigned char PAGESTAND_SCRIPT[] = "'use strict';";
static const char PAGESTAND_ANSWER[] = "{\"stand\":1}\n";
static const pageserve_file PAGESTAND_FILES[] = {{"stand.js", "text/javascript", PAGESTAND_SCRIPT, sizeof PAGESTAND_SCRIPT - 1u}};

static const char PAGESTAND_LEAD[] = "hostsim: ";

static char pagestand_text[PAGESTAND_REQUEST_BYTES];

static pageserve_person pagestand_person(void *context, core_str_t email) {
    (void)context;
    if (!core_str_eq(email, core_str_from_cstr("page01@example.org"))) return (pageserve_person){.standing = PAGESERVE_NOBODY};
    return (pageserve_person){.number = 1, .standing = PAGESERVE_KNOWN};
}

static bool pagestand_begin(void *context, const pageserve_ask *ask) {
    pagestand_seen *seen = context;
    (void)ask;
    seen->steps = 0;
    return true;
}

static pageserve_step pagestand_step(void *context, core_buf_t *lines) {
    pagestand_seen *seen = context;
    seen->steps++;
    if (seen->steps < PAGESTAND_STEPS) return PAGESERVE_MORE;
    core_buf_put_str(lines, core_str_from_cstr(PAGESTAND_ANSWER));
    return PAGESERVE_DONE;
}

static void pagestand_drop(void *context) {
    pagestand_seen *seen = context;
    seen->steps = 0;
}

static core_str_t pagestand_name(void *context) {
    (void)context;
    return core_str_from_cstr("stand");
}

static void pagestand_keep(char *room, core_str_t text) {
    memset(room, 0, PAGESTAND_LINE_BYTES);
    if (text.ptr != NULL && text.len < PAGESTAND_LINE_BYTES) memcpy(room, text.ptr, text.len);
}

static void pagestand_told(void *context, const root_page_facts *facts) {
    pagestand_seen *seen = context;
    core_buf_t line;
    seen->told++;
    seen->memory_given = facts->ports != NULL && facts->ports->context == &fix_sim.memory;
    seen->link_count = facts->link_count;
    pagestand_keep(seen->note, facts->note);
    for (size_t index = 0; index < facts->link_count && index < ROOT_PAGE_LINKS; index++) {
        if (!core_buf_init(&line, seen->links[index], PAGESTAND_LINE_BYTES - 1u)) return;
        core_buf_put_str(&line, facts->links[index].name);
        core_buf_put_str(&line, core_str_from_cstr(" "));
        core_buf_put_str(&line, facts->links[index].address);
    }
}

static bool pagestand_owned(void *context) {
    pagestand_seen *seen = context;
    const fix_book *book = root_state_named(&fix_sim.memory, "desk.book", sizeof(fix_book));
    seen->asked_owner++;
    seen->received_at_open = book == NULL ? 0 : testfit_u32(book->received);
    seen->port_at_open = fix_sim.pages_port;
    seen->keys_port_at_open = fix_sim.keys_port;
    return seen->owned;
}

static const pageserve_asks_ops pagestand_asks_ops = {
    .person = pagestand_person, .begin = pagestand_begin, .step = pagestand_step, .drop = pagestand_drop, .page_name = pagestand_name};

root_club_page pagestand_page = {
    .asks = {.context = &pagestand_book, .ops = &pagestand_asks_ops},
    .told = pagestand_told,
    .owned = pagestand_owned,
    .shell = {PAGESTAND_SHELL, sizeof PAGESTAND_SHELL - 1u},
    .files = PAGESTAND_FILES,
    .file_count = 1,
    .files_mark = "000000000000",
    .base_offset_s = 7200,
    .viewers = true};

bool pagestand_ready(const char *lines) {
    memset(&pagestand_book, 0, sizeof pagestand_book);
    pagestand_book.owned = true;
    if (!vault_ready(lines)) return false;
    fix_root.club_page = &pagestand_page;
    return true;
}

bool pagestand_started(const char *lines) {
    return pagestand_ready(lines) && vault_started() && vault_connector_answers();
}

uint32_t pagestand_request(const char *target, const char *token_name) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, pagestand_text, sizeof pagestand_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("GET "));
    core_buf_put_str(&text, core_str_from_cstr(target));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: club.example.org\r\nSec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    if (core_buf_overflow(&text)) return 0;
    client = hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), pagestand_text, testfit_u32(core_buf_len(&text)));
    return hostsim_client_pages(&fix_sim, client) ? client : 0;
}

uint16_t pagestand_get(const char *target, const char *token_name) {
    uint32_t client = pagestand_request(target, token_name);
    if (client == 0 || hostsim_run_for(&fix_sim, PAGESTAND_WAIT_MS) != HOSTSIM_RUNNING) return 0;
    return vault_status(client);
}

uint32_t pagestand_errors(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < hostsim_line_count(&fix_sim); index++) {
        const hostsim_line *line = hostsim_line_at(&fix_sim, index);
        if (line->error && strncmp(line->text, PAGESTAND_LEAD, sizeof PAGESTAND_LEAD - 1u) == 0) found++;
    }
    return found;
}
