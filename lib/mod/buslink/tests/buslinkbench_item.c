#include "lib/mod/buslink/tests/buslinkbench_item.h"

#include <stddef.h>

buslink_state buslinkbench_initial;
buslink_state buslinkbench_ways;
buslinkbench_book buslinkbench_seen;

const buslink_state buslinkbench_table = {.ways = {.rows = {
    {.list = 2, .system = 1, .kind = BUSLINKBENCH_THERE_NOTE, .fixed_bytes = sizeof(buslinkbench_note),
     .tail_bytes = BUSLINKBENCH_TEXT_MOST, .into = BUSLINKBENCH_NOTE},
    {.list = 2, .system = 1, .kind = BUSLINKBENCH_THERE_COUNT, .fixed_bytes = sizeof(buslinkbench_count), .into = BUSLINKBENCH_COUNT},
    {.list = 2, .system = 1, .kind = BUSLINKBENCH_THERE_LIST, .fixed_bytes = sizeof(buslinkbench_list),
     .tail_bytes = BUSLINKBENCH_PARTS_MOST * sizeof(uint64_t), .record_bytes = sizeof(uint64_t), .into = BUSLINKBENCH_LIST},
    {.list = 2, .system = 2, .kind = BUSLINKBENCH_THERE_COUNT, .fixed_bytes = sizeof(buslinkbench_count), .into = BUSLINKBENCH_COUNT},
    {.list = 3, .system = 1, .kind = BUSLINKBENCH_THERE_COUNT, .fixed_bytes = sizeof(buslinkbench_count), .into = BUSLINKBENCH_COUNT},
}}};

static const ev_field note_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(buslinkbench_note, number), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(buslinkbench_note, text_bytes), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(buslinkbench_note, reserved), .count = 1},
};
static const ev_field count_fields[] = {{.name = "number", .scalar = EV_U64, .count = 1}};
static const ev_field list_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(buslinkbench_list, number), .count = 1},
    {.name = "parts", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = offsetof(buslinkbench_list, parts), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(buslinkbench_list, reserved), .count = 1},
};
static const ev_field part_fields[] = {{.name = "part", .scalar = EV_U64, .count = 1}};

static const ev_entry note_entry = {.name = "item.note", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buslinkbench_note),
                                    .fields = note_fields, .field_count = 3, .tail = EV_TAIL_TEXT,
                                    .tail_max_bytes = BUSLINKBENCH_TEXT_MOST};
static const ev_entry count_entry = {.name = "item.count", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(buslinkbench_count), .fields = count_fields, .field_count = 1};
static const ev_entry list_entry = {.name = "item.list", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(buslinkbench_list),
                                    .fields = list_fields, .field_count = 3, .tail = EV_TAIL_RECORDS,
                                    .tail_max_bytes = BUSLINKBENCH_PARTS_MOST * sizeof(uint64_t),
                                    .tail_record_bytes = sizeof(uint64_t), .tail_fields = part_fields, .tail_field_count = 1};
static const ev_entry loose_entry = {.name = "item.loose", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                     .fixed_bytes = sizeof(buslinkbench_count), .fields = count_fields, .field_count = 1};

static void fold_note(void *state, const ev_head *head, const unsigned char *payload) {
    buslinkbench_book *book = state;
    (void)head;
    (void)payload;
    book->notes++;
}

static void fold_count(void *state, const ev_head *head, const unsigned char *payload) {
    buslinkbench_book *book = state;
    (void)head;
    (void)payload;
    book->counted++;
}

static void fold_list(void *state, const ev_head *head, const unsigned char *payload) {
    buslinkbench_book *book = state;
    (void)head;
    (void)payload;
    book->lists++;
}

static void fold_refused(void *state, const ev_head *head, const unsigned char *payload) {
    buslinkbench_book *book = state;
    (void)head;
    (void)payload;
    book->refused++;
}

static void fold_peer(void *state, const ev_head *head, const unsigned char *payload) {
    buslinkbench_book *book = state;
    (void)head;
    (void)payload;
    book->peers++;
}

static const ev_fold book_folds[] = {
    {.kind = BUSLINKBENCH_NOTE, .least = sizeof(buslinkbench_note), .entry = &note_entry, .fold = fold_note},
    {.kind = BUSLINKBENCH_COUNT, .least = sizeof(buslinkbench_count), .entry = &count_entry, .fold = fold_count},
    {.kind = BUSLINKBENCH_LIST, .least = sizeof(buslinkbench_list), .entry = &list_entry, .fold = fold_list},
    {.kind = BUSLINKBENCH_REFUSED, .least = sizeof(buslink_refused), .entry = &buslink_refused_entry, .fold = fold_refused},
    {.kind = BUSLINKBENCH_PEER, .least = sizeof(buslink_peer), .entry = &buslink_peer_entry, .fold = fold_peer},
};
static const ev_selector book_selector = {.name = "item.book", .bytes = sizeof(buslinkbench_book), .folds = book_folds,
                                          .fold_count = sizeof book_folds / sizeof book_folds[0]};
static const ev_module book_module = {.name = "item.book", .selectors = &book_selector, .selector_count = 1,
                                      .state_bytes = sizeof(buslinkbench_book)};

static const ev_entry *const entries[] = {&buslink_arrived_entry, &buslink_hole_entry, &buslink_refused_entry, &buslink_peer_entry,
                                          &note_entry, &count_entry, &list_entry, &loose_entry};
static const ev_catalog *const libraries[] = {&buslink_library};
static const ev_catalog catalog = {.name = "shop.item", .scope = 1, .entries = entries, .entry_count = sizeof entries / sizeof entries[0],
                                   .libraries = libraries, .library_count = 1};
static const ev_bind binds[] = {{.slot = BUSLINK_FIRST_SLOT, .kind = BUSLINKBENCH_NOTE},
                                {.slot = BUSLINK_FIRST_SLOT + 1, .kind = BUSLINKBENCH_COUNT},
                                {.slot = BUSLINK_FIRST_SLOT + BUSLINK_SLOTS - 1, .kind = BUSLINKBENCH_LIST}};
static const ev_instance instances[] = {
    {.module = &buslink_module, .state = &buslinkbench_ways, .initial = &buslinkbench_initial, .state_bytes = sizeof buslinkbench_ways,
     .binds = binds, .bind_count = 3},
    {.module = &book_module, .state = &buslinkbench_seen, .state_bytes = sizeof buslinkbench_seen},
};

const ev_subsystem buslinkbench_subsystem = {.name = "item", .catalog = &catalog, .instances = instances, .instance_count = 2};
const ev_kind_ref buslinkbench_inputs[2] = {{BUSLINKBENCH_ARRIVED, &buslink_arrived_entry}, {BUSLINKBENCH_PEER, &buslink_peer_entry}};

static const ev_system shop = {.name = "shop", .subsystems = &buslinkbench_subsystem, .subsystem_count = 1, .inputs = buslinkbench_inputs,
                               .input_count = 2, .step_bytes = BUSLINKBENCH_STEP_BYTES, .inbox_bytes = BUSLINKBENCH_INBOX_BYTES,
                               .inbox_inputs = BUSLINKBENCH_INBOX_INPUTS};
static const ev_system *const systems[] = {&shop};

const ev_application buslinkbench_application = {.name = "buslinkbench", .systems = systems, .system_count = 1};
