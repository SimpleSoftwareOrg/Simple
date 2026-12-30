#include "lib/rt/evhost/tests/swap_kit.h"

#include <stddef.h>
#include <string.h>

enum { RULE = 77, SHARED_ENTRY = 3 };

static const unsigned char front_digests[SWAP_BOXES] = {0xC0, 0xC1};

swap_box swap_boxes[SWAP_BOXES];

static void emit_note(ev_out *out, uint16_t kind, uint64_t value) {
    pair_note note = {.value = value};
    unsigned char *bytes = ev_reserve(out, kind, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static void ask_by_the_rule(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const swap_rules *rules = ev_view_state(view, 0, sizeof *rules);
    desk_ask ask;
    (void)head;
    if (rules == NULL || *rules->row != RULE) return;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_REPLY) emit_note(out, DESK_REPLY, ask.value);
    if (ask.act == ACT_ORDER) emit_note(out, DESK_ORDER, ask.value);
    if (ask.act == ACT_EFFECT) emit_note(out, DESK_EFFECT, ask.value);
}

static const ev_entry *own_entry(const swap_box *box, const ev_entry *entry) {
    for (uint32_t index = 0; index < SWAP_ENTRIES; index++) {
        if (front_desk_catalog.entries[index] == entry) return box->listed[index];
    }
    return entry;
}

static void make_entries(swap_box *box) {
    for (uint32_t index = 0; index < SWAP_ENTRIES; index++) {
        box->entries[index] = *front_desk_catalog.entries[index];
        box->listed[index] = index == SHARED_ENTRY ? front_desk_catalog.entries[index] : &box->entries[index];
    }
    box->catalog = front_desk_catalog;
    box->catalog.entries = box->listed;
    box->foreign = front_foreign_catalog;
    box->input = (ev_kind_ref){.kind = DESK_ASK, .entry = &box->entries[0]};
    box->outlets[0] = (ev_kind_ref){.kind = DESK_REPLY, .entry = &box->entries[1]};
    box->outlets[1] = (ev_kind_ref){.kind = DESK_EFFECT, .entry = &box->entries[2]};
}

static void make_rows(swap_box *box) {
    memcpy(box->handlers, desk_clerk_module.handlers, sizeof box->handlers);
    memcpy(box->folds, desk_clerk_module.selectors[0].folds, sizeof box->folds);
    for (uint32_t row = 0; row < SWAP_HANDLERS; row++) {
        ev_handler *handler = &box->handlers[row];
        for (uint16_t emit = 0; emit < handler->emit_count; emit++) {
            box->emits[row][emit] = handler->emits[emit];
            box->emits[row][emit].entry = own_entry(box, handler->emits[emit].entry);
        }
        handler->emits = box->emits[row];
        handler->entry = own_entry(box, handler->entry);
    }
    for (uint32_t row = 0; row < SWAP_FOLDS; row++) box->folds[row].entry = own_entry(box, box->folds[row].entry);
}

static void make_module(swap_box *box) {
    box->module = desk_clerk_module;
    make_rows(box);
    box->handlers[0].handle = ask_by_the_rule;
    box->selectors[0] = desk_clerk_module.selectors[0];
    box->selectors[0].folds = box->folds;
    box->selectors[1] = (ev_selector){.name = "desk.rules", .offset = offsetof(swap_state, rules), .bytes = sizeof(swap_rules)};
    box->read = (ev_read){.selector = "desk.rules", .bytes = sizeof(swap_rules)};
    box->module.handlers = box->handlers;
    box->module.selectors = box->selectors;
    box->module.selector_count = 2;
    box->module.reads = &box->read;
    box->module.read_count = 1;
    box->module.state_bytes = sizeof(swap_state);
    box->row = RULE;
    box->initial.rules.row = &box->row;
    box->instance = (ev_instance){.module = &box->module, .state = &box->state, .initial = &box->initial, .state_bytes = sizeof box->state};
}

static void make_application(swap_box *box) {
    box->system = *pair_application.systems[FRONT];
    box->subsystem = box->system.subsystems[0];
    box->subsystem.catalog = &box->catalog;
    box->subsystem.instances = &box->instance;
    box->system.subsystems = &box->subsystem;
    box->system.foreign = &box->foreign;
    box->system.inputs = &box->input;
    box->system.outlets = box->outlets;
    box->systems[FRONT] = &box->system;
    box->systems[BACK] = pair_application.systems[BACK];
    memcpy(box->routes, pair_application.routes, sizeof box->routes);
    box->application = pair_application;
    box->application.systems = box->systems;
    box->application.routes = box->routes;
}

void swap_kit_make(uint32_t number) {
    swap_box *box = &swap_boxes[number];
    memset(box, 0, sizeof *box);
    make_entries(box);
    make_module(box);
    make_application(box);
    box->codes[FRONT].form = EV_VERSION_SHARED_OBJECT;
    box->codes[FRONT].digest[0] = front_digests[number];
    box->codes[BACK].form = EV_VERSION_PROGRAM;
    box->codes[BACK].digest[0] = 0xD0;
}

void swap_kit_turn_state(uint32_t number) {
    swap_box *box = &swap_boxes[number];
    swap_rules rules = box->initial.rules;
    ev_selector tally = box->selectors[0];
    box->selectors[0] = box->selectors[1];
    box->selectors[0].offset = 0;
    box->selectors[1] = tally;
    box->selectors[1].offset = sizeof rules;
    memset(&box->initial, 0, sizeof box->initial);
    memcpy(&box->initial, &rules, sizeof rules);
}

void swap_kit_break(uint32_t number) {
    memset(&swap_boxes[number], SWAP_POISON, sizeof swap_boxes[number]);
}

evhost_config swap_kit_config(uint32_t number) {
    evhost_config config = evhost_kit_config(&swap_boxes[number].application);
    config.codes = swap_boxes[number].codes;
    config.code_count = SWAP_SYSTEMS;
    return config;
}

uint64_t swap_kit_reserve(const ev_application *application) {
    static evhost_config config;
    config = evhost_kit_config(application);
    return config.reserve_bytes;
}

evhost_swap_args swap_kit_args(uint32_t number) {
    static evhost_config other;
    const ev_application *application = &swap_boxes[number].application;
    other = evhost_kit_config(application);
    if (kit_host.config.tables.kinds == other.tables.kinds) other = kit_second_config(application);
    return (evhost_swap_args){.application = application, .codes = swap_boxes[number].codes, .tables = other.tables};
}

evhost_rc swap_kit_to(uint32_t number) {
    evhost_swap_args args = swap_kit_args(number);
    return evhost_swap(&kit_host, &args, NULL);
}
