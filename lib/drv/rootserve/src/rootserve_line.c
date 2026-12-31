#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/fmt/wsframe/wsframe.h"

enum { LINE_MAX_LINES = 20 };

static const char LINE_NO_HANDLER[] = "--line-port needs a line handler in the application; going on without it";
static const char LINE_NO_SITE[] = "--line-port needs PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE; going on without it";
static const char LINE_NO_SEAT[] = "the program has no place for the line driver; going on without it";
static const char LINE_NO_PAGES[] = "--line-port needs the pages, and they are not served; going on without it";
static const char LINE_NO_DRIVER[] = "the line driver did not initialise; going on without it";
static const char LINE_NO_PORT[] = "cannot listen for line on 127.0.0.1; going on without it";

static bool line_sound(const root_line *line) {
    return line != NULL && line->mark != NULL && line->state != NULL;
}

int32_t root_line_take(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_pageline *lines = &memory->pageline;
    lines->line = NULL;
    lines->planned = false;
    if (memory->args.line_port == 0) return ROOT_GOING;
    if (!memory->pages.planned) {
        root_warn(crew, LINE_NO_SITE);
        return ROOT_GOING;
    }
    if (!line_sound(memory->pages.page->line)) {
        root_warn(crew, LINE_NO_HANDLER);
        return ROOT_GOING;
    }
    lines->line = memory->pages.page->line;
    lines->planned = true;
    return ROOT_GOING;
}

static bool line_wire_nothing(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static bool line_slot_send_busy(const pageline_slot *slot) {
    return slot->out_sent < slot->out_len || slot->ctrl_sent < slot->ctrl_len || slot->close_pending || slot->record.over_queued;
}

static bool line_slot_calm(const pageline *driver, uint32_t index) {
    const pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_FREE || slot->phase == PAGELINE_WAIT_HEAD) return true;
    if (slot->phase == PAGELINE_HEAD) return driver->head_owner != index || driver->head_len == 0;
    if (slot->phase != PAGELINE_WAIT_GREETING && slot->phase != PAGELINE_OPEN) return false;
    return !line_slot_send_busy(slot);
}

bool root_line_calm(const void *self) {
    const pageline *driver = self;
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (!line_slot_calm(driver, index)) return false;
    }
    return true;
}

bool root_line_rests(const void *self) {
    return root_line_calm(self);
}

static plis_rc_t line_send_one(pageline *driver, uint32_t index, plis_bytes_t chunk, size_t *taken) {
    plis_rc_t result = plis_send(driver->config.listener, index, chunk, taken);
    if (result == PLIS_OK && (*taken == 0 || *taken > chunk.len)) return PLIS_NET;
    return result;
}

static plis_rc_t line_drain_buf(pageline *driver, uint32_t index, bool control) {
    pageline_slot *slot = &driver->slots[index];
    uint8_t *buffer = control ? slot->ctrl_buf : slot->out_buf;
    size_t *sent_ptr = control ? &slot->ctrl_sent : &slot->out_sent;
    size_t *len_ptr = control ? &slot->ctrl_len : &slot->out_len;
    bool *blocked_ptr = control ? &slot->ctrl_blocked : &slot->send_blocked;
    plis_rc_t result = PLIS_OK;
    while (result == PLIS_OK && *sent_ptr < *len_ptr) {
        size_t taken = 0;
        result = line_send_one(driver, index, (plis_bytes_t){buffer + *sent_ptr, *len_ptr - *sent_ptr}, &taken);
        if (result == PLIS_OK) *sent_ptr += taken;
    }
    if (*sent_ptr == *len_ptr) {
        *sent_ptr = 0;
        *len_ptr = 0;
    }
    *blocked_ptr = result == PLIS_AGAIN && *sent_ptr < *len_ptr;
    return result;
}

static void line_shut_after_send(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_UPGRADE_SEND) {
        slot->phase = PAGELINE_WAIT_GREETING;
        return;
    }
    if (slot->phase == PAGELINE_REFUSE_SEND || slot->phase == PAGELINE_CLOSING) {
        plis_drop_conn(driver->config.listener, index);
        root_wipe(slot, sizeof *slot);
    }
}

static void line_shut_slot(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    plis_rc_t result;
    if (slot->phase == PAGELINE_FREE) return;
    if (slot->out_sent >= slot->out_len && slot->ctrl_sent >= slot->ctrl_len) return;
    result = line_drain_buf(driver, index, false);
    if (result == PLIS_OK) result = line_drain_buf(driver, index, true);
    if (result == PLIS_OK) {
        line_shut_after_send(driver, index);
    } else if (result != PLIS_AGAIN || slot->phase == PAGELINE_REFUSE_SEND) {
        plis_drop_conn(driver->config.listener, index);
        root_wipe(slot, sizeof *slot);
    }
}

static void line_turn(void *self, const drv_turn *turn) {
    pageline *driver = self;
    if (driver == NULL || turn == NULL || !driver->listening) return;
    if (turn->shut) {
        for (uint32_t index = 0; index < PAGELINE_LINES; index++) line_shut_slot(driver, index);
        return;
    }
    pageline_turn(driver, turn);
}

static bool line_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static bool line_never_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops line_driver_ops = {.take = line_take, .idle_ms = pageline_idle, .turn = line_turn, .busy = line_never_busy,
                                        .rests = root_line_rests, .calm = root_line_calm};

static drv line_port(const root_crew *crew) {
    root_pageline *lines = &crew->memory->pageline;
    if (lines->server.config.host == NULL) return root_idle_driver();
    return (drv){.self = &lines->server, .ops = &line_driver_ops};
}

static bool line_seatable(const root_driver_spec *drivers, uint8_t count) {
    if (drivers == NULL || count == 0 || count >= DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == ROOT_DRIVER_LINE) return false;
    }
    return true;
}

static void line_table(root_pageline *lines, const root_driver_spec *drivers, uint8_t count) {
    const uint8_t socket_slot = core_low_u8(count - 1u);
    for (uint8_t index = 0; index < count; index++) {
        lines->table[index] = drivers[index];
        if (drivers[index].slot == socket_slot) lines->table[index].slot = count;
    }
    lines->table[count] = (root_driver_spec){.driver_id = ROOT_DRIVER_LINE, .slot = socket_slot, .start = root_line_init,
                                             .port = line_port, .wire = line_wire_nothing,
                                             .failure = "cannot start: the line driver did not initialise"};
    lines->table_count = core_low_u8(count + 1u);
}

int32_t root_line_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count) {
    root_pageline *lines = &crew->memory->pageline;
    if (!lines->planned) return ROOT_GOING;
    if (line_seatable(drivers, count)) {
        line_table(lines, drivers, count);
        return ROOT_GOING;
    }
    lines->planned = false;
    root_warn(crew, LINE_NO_SEAT);
    return ROOT_GOING;
}

static pageline_person line_person_of(pageserve_person found) {
    if (found.standing == PAGESERVE_KNOWN) return (pageline_person){.number = found.number, .standing = PAGELINE_KNOWN};
    if (found.standing == PAGESERVE_LEFT) return (pageline_person){.number = found.number, .standing = PAGELINE_LEFT};
    if (found.standing == PAGESERVE_PAUSED) return (pageline_person){.number = found.number, .standing = PAGELINE_PAUSED};
    return (pageline_person){.standing = PAGELINE_NOBODY};
}

static pageline_person line_person(void *context, core_str_t email) {
    root_memory *memory = context;
    const root_club_page *page = memory->pages.page;
    pageserve_person found;
    if (page == NULL || page->asks.ops == NULL || page->asks.ops->person == NULL) return (pageline_person){.standing = PAGELINE_NOBODY};
    memory->pageline.in_call = true;
    found = page->asks.ops->person(page->asks.context, email);
    memory->pageline.in_call = false;
    return line_person_of(found);
}

static uint64_t line_mark(void *context) {
    root_memory *memory = context;
    const root_line *line = memory->pageline.line;
    uint64_t mark;
    if (line == NULL || line->mark == NULL) return 0;
    memory->pageline.in_call = true;
    mark = line->mark(memory->pages.page->asks.context, &memory->pages.ports);
    memory->pageline.in_call = false;
    return mark;
}

static pageline_state line_state(void *context, pageline_person person, core_str_t address, uint64_t since_mark) {
    root_memory *memory = context;
    const root_line *line = memory->pageline.line;
    const root_line_ask ask = {.ports = &memory->pages.ports, .person = person, .address = address, .since_mark = since_mark};
    pageline_state state;
    if (line == NULL || line->state == NULL) return PAGELINE_PAGE_GONE;
    memory->pageline.in_call = true;
    state = line->state(memory->pages.page->asks.context, &ask);
    memory->pageline.in_call = false;
    return state;
}

static bool line_me(void *context, pageline_person person, core_buf_t *signs) {
    root_memory *memory = context;
    const root_line *line = memory->pageline.line;
    bool known;
    if (line == NULL || line->signs == NULL) return false;
    memory->pageline.in_call = true;
    known = line->signs(memory->pages.page->asks.context, &memory->pages.ports, person.number, signs);
    memory->pageline.in_call = false;
    return known;
}

static const pageline_asks_ops line_asks_ops = {.person = line_person, .mark = line_mark, .state = line_state, .signs = line_me};

static bool line_begin(const root_crew *crew) {
    root_memory *memory = crew->memory;
    pageline_config config;
    config = (pageline_config){.host = &memory->host,
                               .listener = crew->world->line_listener,
                               .mono = crew->world->mono,
                               .wall = crew->world->wall,
                               .signin = {.site = root_pages_site(memory), .context = memory, .keys = root_keys_of},
                               .asks = {.context = memory, .ops = &line_asks_ops},
                               .max_lines = LINE_MAX_LINES};
    return pageline_init(&memory->pageline.server, &config);
}

static void line_leave_out(const root_crew *crew, const char *cause) {
    root_pageline *lines = &crew->memory->pageline;
    lines->planned = false;
    lines->listening = false;
    root_warn(crew, cause);
}

bool root_line_init(const root_crew *crew) {
    const root_memory *memory = crew->memory;
    if (!memory->pageline.planned || memory->args.line_port == 0) return true;
    if (!memory->pages.served) line_leave_out(crew, LINE_NO_PAGES);
    else if (!line_begin(crew)) line_leave_out(crew, LINE_NO_DRIVER);
    return true;
}

bool root_line_serves(const root_memory *memory) {
    return memory->pageline.server.config.host != NULL && memory->pages.listening;
}

static void line_say_port(const root_crew *crew, uint16_t port) {
    core_buf_t text;
    if (!core_buf_init(&text, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&text, "serving line on http://127.0.0.1:");
    core_buf_put_u64(&text, port);
    root_line_put(&text, "/live");
    root_line_say(crew, &text, false);
}

void root_line_listen(const root_crew *crew) {
    root_pageline *lines = &crew->memory->pageline;
    uint16_t port = crew->memory->args.line_port;
    if (lines->server.config.host == NULL) return;
    if (!root_line_serves(crew->memory)) {
        line_leave_out(crew, LINE_NO_PAGES);
        return;
    }
    if (crew->memory->held.line) {
        lines->listening = true;
        return;
    }
    lines->listening = pageline_listen(&lines->server, &port);
    if (!lines->listening) {
        root_warn(crew, LINE_NO_PORT);
        return;
    }
    line_say_port(crew, port);
}

void root_line_park(const root_memory *memory, root_line_parked *parked) {
    const pageline *driver = &memory->pageline.server;
    memset(parked, 0, sizeof *parked);
    if (!memory->pageline.listening) return;
    parked->next_order = driver->next_order;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        const pageline_slot *slot = &driver->slots[index];
        if (slot->phase != PAGELINE_WAIT_GREETING && slot->phase != PAGELINE_OPEN) continue;
        parked->slots[index] = *slot;
        parked->slots[index].reader.message_buf = NULL;
        parked->mask |= 1u << index;
    }
}

void root_line_restore(root_memory *memory, root_line_parked *parked) {
    pageline *driver = &memory->pageline.server;
    if (driver->config.host == NULL || parked->mask == 0) return;
    if (parked->next_order > driver->next_order) driver->next_order = parked->next_order;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if ((parked->mask & (1u << index)) == 0) continue;
        driver->slots[index] = parked->slots[index];
        driver->slots[index].reader.message_buf = driver->slots[index].in_buf;
        driver->slots[index].rights_due_ms = 0;
    }
    root_wipe(parked, sizeof *parked);
}

void root_line_close_all(const root_crew *crew, root_line_parked *parked) {
    plis_t *listener = crew->world->line_listener;
    uint8_t frame[PAGELINE_CONTROL_ROOM];
    size_t len = wsframe_write_close(WSFRAME_CLOSE_GOING_AWAY, (wsframe_bytes){NULL, 0}, frame, sizeof frame);
    uint32_t sent_count = 0;
    if (listener != NULL && plis_is_listening(listener) && len > 0) {
        for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
            size_t sent = 0;
            if ((parked->mask & (1u << index)) == 0) continue;
            if (plis_send(listener, index, (plis_bytes_t){frame, len}, &sent) == PLIS_OK && sent == len) sent_count++;
        }
    }
    if (sent_count < UINT32_MAX) root_wipe(parked, sizeof *parked);
}

void root_line_end(const root_crew *crew) {
    root_pageline *lines = &crew->memory->pageline;
    if (lines->listening) {
        pageline_stop(&lines->server);
        plis_drop(crew->world->line_listener);
    }
    lines->listening = false;
    root_wipe(&lines->server, sizeof lines->server);
}
