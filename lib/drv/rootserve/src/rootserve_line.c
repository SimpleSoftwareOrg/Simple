#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/fmt/wsframe/wsframe.h"

enum {
    LINE_WS_HEAD_FIRST = 1,
    LINE_WS_FLAG_IN_MESSAGE = 2
};

static const char LINE_NO_HANDLER[] = "cannot start: --line-port needs a line handler in the application";
static const char LINE_NO_SITE[] = "cannot start: --line-port needs PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE";
static const char LINE_NO_SEAT[] = "cannot start: the program has no place for the line driver";
static const char LINE_NO_PORT[] = "cannot listen for line on 127.0.0.1; going on without it";

static bool line_sound(const root_line *line) {
    return line != NULL && line->mark != NULL && line->state != NULL;
}

int32_t root_line_take(const root_crew *crew, const root_line *line) {
    root_memory *memory = crew->memory;
    root_pageline *lines = &memory->pageline;
    lines->line = NULL;
    lines->planned = false;
    if (memory->args.line_port == 0) return ROOT_GOING;
    if (!line_sound(line)) return lines->allow_missing ? ROOT_GOING : root_fail(crew, LINE_NO_HANDLER);
    if (!memory->pages.planned) return lines->allow_missing ? ROOT_GOING : root_fail(crew, LINE_NO_SITE);
    lines->line = line;
    lines->planned = true;
    return ROOT_GOING;
}

static bool line_wire_nothing(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static bool line_reader_busy(const wsframe_reader *reader) {
    if (reader->message_len > 0 || (reader->flags & LINE_WS_FLAG_IN_MESSAGE) != 0) return true;
    return reader->state != 0 && reader->state != LINE_WS_HEAD_FIRST;
}

static bool line_slot_send_busy(const pageline_slot *slot) {
    return slot->out_sent < slot->out_len || slot->ctrl_sent < slot->ctrl_len || slot->close_pending || slot->record.over_queued;
}

static bool line_slot_owed(const pageline_slot *slot) {
    return slot->record.owed_changed != 0 || slot->record.owed_gone != 0 || slot->record.owed_alive;
}

static bool line_slot_calm(const pageline *driver, uint32_t index) {
    const pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_FREE || slot->phase == PAGELINE_WAIT_HEAD) return true;
    if (slot->phase == PAGELINE_HEAD) return driver->head_owner != index || driver->head_len == 0;
    if (slot->phase != PAGELINE_WAIT_GREETING && slot->phase != PAGELINE_OPEN) return false;
    if (slot->raw_len > 0 || line_reader_busy(&slot->reader)) return false;
    return !line_slot_send_busy(slot) && !line_slot_owed(slot);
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
    drv base;
    if (driver == NULL || turn == NULL || !driver->listening) return;
    if (turn->shut) {
        for (uint32_t index = 0; index < PAGELINE_LINES; index++) line_shut_slot(driver, index);
        return;
    }
    base = pageline_driver(driver);
    base.turn(base.self, turn);
}

static drv line_port(const root_crew *crew) {
    root_pageline *lines = &crew->memory->pageline;
    drv port;
    if (lines->server.config.host == NULL) return root_idle_driver();
    port = pageline_driver(&lines->server);
    port.turn = line_turn;
    port.calm = root_line_calm;
    port.rests = root_line_rests;
    return port;
}

static bool line_seatable(const root_driver_spec *drivers, uint8_t count) {
    if (drivers == NULL || count == 0 || count >= DRVLOOP_DRIVERS) return false;
    for (uint8_t index = 0; index < count; index++) {
        if (drivers[index].driver_id == ROOT_DRIVER_LINE) return false;
    }
    return true;
}

static void line_table(root_pageline *lines, const root_driver_spec *drivers, uint8_t count) {
    const uint8_t socket_slot = (count - 1u) & UINT8_MAX;
    for (uint8_t index = 0; index < count; index++) {
        lines->table[index] = drivers[index];
        if (drivers[index].slot == socket_slot) lines->table[index].slot = count;
    }
    lines->table[count] = (root_driver_spec){.driver_id = ROOT_DRIVER_LINE, .slot = socket_slot, .start = root_line_init,
                                             .port = line_port, .wire = line_wire_nothing,
                                             .failure = "cannot start: the line driver did not initialise"};
    lines->table_count = (count + 1u) & UINT8_MAX;
}

int32_t root_line_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count) {
    root_pageline *lines = &crew->memory->pageline;
    if (!lines->planned) return ROOT_GOING;
    if (line_seatable(drivers, count)) {
        line_table(lines, drivers, count);
        return ROOT_GOING;
    }
    lines->planned = false;
    if (!lines->allow_missing) return root_fail(crew, LINE_NO_SEAT);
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
    if (page == NULL || page->asks.person == NULL) return (pageline_person){.standing = PAGELINE_NOBODY};
    memory->pageline.in_call = true;
    found = page->asks.person(page->asks.context, email);
    memory->pageline.in_call = false;
    return line_person_of(found);
}

static uint64_t line_mark(void *context) {
    root_memory *memory = context;
    const root_line *line = memory->pageline.line;
    uint64_t mark;
    if (line == NULL || line->mark == NULL) return 0;
    memory->pageline.in_call = true;
    mark = line->mark(line->context, &memory->pages.ports);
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
    state = line->state(line->context, &ask);
    memory->pageline.in_call = false;
    return state;
}

bool root_line_init(const root_crew *crew) {
    root_memory *memory = crew->memory;
    root_pageline *lines = &memory->pageline;
    pageline_config config;
    if (!lines->planned) return true;
    if (crew->world->line_listener == NULL || memory->args.line_port == 0) return memory->held.line;
    if (!memory->pages.served) return false;
    config = (pageline_config){.host = &memory->host,
                               .listener = crew->world->line_listener,
                               .mono = crew->world->mono,
                               .wall = crew->world->wall,
                               .signin = {.site = root_pages_site(memory), .context = memory, .keys = root_keys_of},
                               .asks = {.context = memory, .person = line_person, .mark = line_mark, .state = line_state},
                               .max_lines = 0};
    return pageline_init(&lines->server, &config);
}

void root_line_listen(const root_crew *crew) {
    root_pageline *lines = &crew->memory->pageline;
    uint16_t port = crew->memory->args.line_port;
    core_buf_t text;
    if (lines->server.config.host == NULL) return;
    if (crew->memory->held.line) {
        lines->listening = true;
        return;
    }
    lines->listening = pageline_listen(&lines->server, &port);
    if (!lines->listening) {
        root_warn(crew, LINE_NO_PORT);
        return;
    }
    if (!core_buf_init(&text, crew->memory->line, sizeof crew->memory->line)) return;
    root_line_put(&text, "serving line on http://127.0.0.1:");
    core_buf_put_u64(&text, port);
    root_line_put(&text, "/live");
    root_line_say(crew, &text, false);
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
