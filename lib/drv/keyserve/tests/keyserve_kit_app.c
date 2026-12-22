#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/tests/keyserve_kit.h"
#include "lib/rt/evcat/evcat.h"

enum { KIT_ACTIONS = 6, KIT_INBOX_BYTES = 16384, KIT_CHANGED_BYTES = 32, KIT_PAGED_BYTES = 8 };

typedef enum keyserve_kit_wish { KIT_NEVER = 0, KIT_MUST = 1, KIT_ANY = 2 } keyserve_kit_wish;

typedef struct keyserve_kit_rule {
    keyserve_kit_wish person;
    keyserve_kit_wish change;
    keyserve_kit_wish set;
    keyserve_kit_wish previous;
} keyserve_kit_rule;

_Static_assert(sizeof(keyserve_kit_changed) == KIT_CHANGED_BYTES, "the event has no hidden bytes");
_Static_assert(sizeof(keyserve_kit_paged) == KIT_PAGED_BYTES, "the event has no hidden bytes");

static const keyserve_kit_rule action_rules[KIT_ACTIONS + 1] = {
    [KEYSERVE_ACTION_SET] = {KIT_MUST, KIT_MUST, KIT_MUST, KIT_ANY},
    [KEYSERVE_ACTION_BACK] = {KIT_MUST, KIT_MUST, KIT_MUST, KIT_MUST},
    [KEYSERVE_ACTION_REMOVED] = {KIT_MUST, KIT_MUST, KIT_NEVER, KIT_NEVER},
    [KEYSERVE_ACTION_FOUND_AT_START] = {KIT_ANY, KIT_MUST, KIT_ANY, KIT_ANY},
    [KEYSERVE_ACTION_MISSING_AT_START] = {KIT_NEVER, KIT_NEVER, KIT_NEVER, KIT_NEVER}};

keyserve_kit_state keyserve_kit_book;
bool keyserve_kit_events_fit;
bool keyserve_kit_event_bent;

static const ev_field changed_fields[] = {
    {.name = "at_utc", .scalar = EV_I64, .offset = offsetof(keyserve_kit_changed, at_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(keyserve_kit_changed, change), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(keyserve_kit_changed, person), .count = 1},
    {.name = "fingerprint", .scalar = EV_U8, .offset = offsetof(keyserve_kit_changed, fingerprint), .count = KEYBOOK_FINGERPRINT_BYTES},
    {.name = "number", .scalar = EV_U8, .offset = offsetof(keyserve_kit_changed, number), .count = 1,
     .bounded = true, .low = 1, .high = KEYBOOK_KEYS},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(keyserve_kit_changed, action), .count = 1,
     .bounded = true, .low = 1, .high = KIT_ACTIONS},
    {.name = "is_set", .scalar = EV_U8, .offset = offsetof(keyserve_kit_changed, is_set), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "has_previous", .scalar = EV_U8, .offset = offsetof(keyserve_kit_changed, has_previous), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyserve_kit_changed, reserved), .count = 4},
};

static const ev_entry changed_entry = {.name = "kit.key_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                       .fixed_bytes = sizeof(keyserve_kit_changed), .fields = changed_fields,
                                       .field_count = sizeof changed_fields / sizeof changed_fields[0]};

static const ev_field paged_fields[] = {
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(keyserve_kit_paged, address_bytes),
     .count = 1, .bounded = true, .low = 0, .high = KEYSERVE_ADDRESS_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(keyserve_kit_paged, reserved), .count = 6},
};

static const ev_entry paged_entry = {.name = "kit.key_page", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(keyserve_kit_paged), .fields = paged_fields,
                                     .field_count = sizeof paged_fields / sizeof paged_fields[0],
                                     .tail = EV_TAIL_TEXT, .tail_max_bytes = KEYSERVE_ADDRESS_BYTES};

static bool keyserve_kit_marked(const keyserve_kit_changed *event) {
    static const uint8_t none[KEYBOOK_FINGERPRINT_BYTES] = {0};
    return memcmp(event->fingerprint, none, sizeof none) != 0;
}

static bool keyserve_kit_rule_fits(keyserve_kit_wish wish, bool holds) {
    return wish == KIT_ANY || holds == (wish == KIT_MUST);
}

static bool keyserve_kit_action_fits(const keyserve_kit_changed *event) {
    const keyserve_kit_rule *rule;
    if (event->action == 0 || event->action > KIT_ACTIONS) return false;
    rule = &action_rules[event->action];
    return keyserve_kit_rule_fits(rule->person, event->person != 0) && keyserve_kit_rule_fits(rule->change, event->change != 0) &&
           keyserve_kit_rule_fits(rule->set, event->is_set != 0) && keyserve_kit_rule_fits(rule->previous, event->has_previous != 0);
}

static bool keyserve_kit_event_fits(const keyserve_kit_changed *event) {
    if (!keyserve_kit_events_fit || event->at_utc < 1) return false;
    if (keyserve_kit_marked(event) != (event->is_set != 0)) return false;
    if (event->is_set == 0 && event->has_previous != 0) return false;
    return keyserve_kit_action_fits(event);
}

static bool keyserve_kit_small(uint32_t whole, uint8_t *part) {
    if (whole > UINT8_MAX) return false;
    memcpy(part, &whole, sizeof *part);
    return true;
}

uint32_t keyserve_kit_write_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity) {
    keyserve_kit_changed event = {.at_utc = news->at_utc, .change = news->change, .person = news->person,
                                  .is_set = news->is_set ? 1u : 0u, .has_previous = news->has_previous ? 1u : 0u};
    if (capacity < sizeof event || !keyserve_kit_small(news->number, &event.number)) return 0;
    if (!keyserve_kit_small(news->action, &event.action)) return 0;
    memcpy(event.fingerprint, news->fingerprint, sizeof event.fingerprint);
    if (!keyserve_kit_event_fits(&event)) return 0;
    if (keyserve_kit_event_bent) event.reserved[0] = 1;
    memcpy(bytes, &event, sizeof event);
    return KIT_CHANGED_BYTES;
}

uint32_t keyserve_kit_write_page(core_str_t address, unsigned char *bytes, uint32_t capacity) {
    keyserve_kit_paged event = {.address_bytes = 0};
    size_t len = address.len;
    if (!keyserve_kit_events_fit || len > KEYSERVE_ADDRESS_BYTES || capacity < sizeof event + len) return 0;
    memcpy(&event.address_bytes, &len, sizeof event.address_bytes);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, address.ptr, len);
    return (uint32_t)KIT_PAGED_BYTES + event.address_bytes;
}

bool keyserve_kit_valid(uint16_t kind, const unsigned char *bytes, uint32_t len) {
    const ev_entry *entry = kind == KEYSERVE_KIT_CHANGED ? &changed_entry : &paged_entry;
    return evcat_layout(entry, bytes, len) == EVCAT_VALID && evcat_values(entry, bytes, len) == EVCAT_VALID;
}

static void keyserve_kit_fold_changed(void *raw_state, const ev_head *head, const unsigned char *payload) {
    keyserve_kit_state *state = raw_state;
    keyserve_kit_changed event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (state->count < KEYSERVE_KIT_SEEN) state->seen[state->count] = event;
    state->count++;
    if (event.number <= KEYBOOK_KEYS) state->known[event.number] = event.change;
}

static void keyserve_kit_fold_page(void *raw_state, const ev_head *head, const unsigned char *payload) {
    keyserve_kit_state *state = raw_state;
    keyserve_kit_paged event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (event.address_bytes > sizeof state->page) return;
    memset(state->page, 0, sizeof state->page);
    memcpy(state->page, payload + sizeof event, event.address_bytes);
    state->page_len = event.address_bytes;
    state->pages++;
}

static const ev_fold folds[] = {
    {.kind = KEYSERVE_KIT_CHANGED, .least = sizeof(keyserve_kit_changed), .entry = &changed_entry, .fold = keyserve_kit_fold_changed},
    {.kind = KEYSERVE_KIT_PAGE, .least = sizeof(keyserve_kit_paged), .entry = &paged_entry, .fold = keyserve_kit_fold_page}};

static const ev_selector selectors[] = {{.name = "kit.keys", .offset = 0, .bytes = sizeof(keyserve_kit_state), .folds = folds,
                                         .fold_count = sizeof folds / sizeof folds[0]}};
static const ev_module module = {.name = "kit.keeper", .selectors = selectors, .selector_count = 1,
                                 .state_bytes = sizeof(keyserve_kit_state)};
static const ev_instance instances[] = {{.module = &module, .state = &keyserve_kit_book, .state_bytes = sizeof keyserve_kit_book}};
static const ev_entry *const entries[] = {&changed_entry, &paged_entry};
static const ev_catalog catalog = {.name = "fixture.kit", .scope = 1, .entries = entries, .entry_count = 2};
static const ev_subsystem subsystems[] = {{.name = "kit", .catalog = &catalog, .instances = instances, .instance_count = 1}};
static const ev_kind_ref inputs[] = {{.kind = KEYSERVE_KIT_CHANGED, .entry = &changed_entry},
                                     {.kind = KEYSERVE_KIT_PAGE, .entry = &paged_entry}};
static const ev_system kit_system = {.name = "keys", .subsystems = subsystems, .subsystem_count = 1, .inputs = inputs, .input_count = 2,
                                     .step_bytes = EV_MAX_EVENT_BYTES + 4096, .inbox_bytes = KIT_INBOX_BYTES,
                                     .inbox_inputs = KEYSERVE_KIT_INBOX};
static const ev_system *const systems[] = {&kit_system};

const ev_application keyserve_kit_application = {.name = "fixture", .systems = systems, .system_count = 1};
