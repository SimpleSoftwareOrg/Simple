#include "lib/mod/landing/hands/tests/hands_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/catalog/landing_checks.h"

enum { KIT_BASE = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS, KIT_AREA = 4194304, KIT_JOURNAL = 16777216, KIT_STEP = 1048576,
       KIT_START_S = 1798100000, KIT_MICROS = 1000000, KIT_BLOBS = 6, KIT_LANDING_KINDS = HANDS_BIND_BLOB_PART };

typedef struct kit_blob {
    uint8_t hash[LANDING_DIGEST_BYTES];
    uint32_t bytes;
    char text[HANDS_KIT_BLOB_ROOM];
} kit_blob;

static const ev_entry *const entries[HANDS_BIND_COUNT] = {
    &landing_offered_entry, &landing_agreed_entry, &landing_answered_entry, &landing_left_entry, &landing_asked_entry,
    &landing_fit_wanted_entry, &landing_opened_entry, &landing_run_over_entry, &landing_fitted_entry, &landing_said_entry,
    &io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry, &proc_start_wanted_entry, &proc_output_stored_entry,
    &proc_exited_entry, &proc_killed_entry, &proc_timed_out_entry, &proc_unknown_entry, &proc_start_refused_entry,
    &clock_tick_entry, &clock_wake_entry,
};

static const ev_catalog *const libraries[] = {&landing_library, &io_library, &proc_library, &clock_library};

static const ev_catalog catalog = {.name = "landing.line", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = entries,
                                   .entry_count = HANDS_BIND_COUNT, .libraries = libraries, .library_count = 4};

static evtest_kit kit;
static hands_state state;
static hands_state initial = {.projects = {.rows = {
    {.project = 1, .memory_limit_bytes = 8000000000, .repository = "/homes/kite.git", .build_name = "kite"},
    {.project = 2, .memory_limit_bytes = 8000000000, .repository = "/homes/rain.git", .build_name = "rain"},
    {.project = 3, .memory_limit_bytes = 8000000000, .repository = "/homes/snow.git", .build_name = "snow"},
}}};
static hands_book saved;
static hands_scratch scratch;
static _Alignas(8) unsigned char area[KIT_AREA];
static _Alignas(8) unsigned char journal[KIT_JOURNAL];
static ev_bind binds[HANDS_BIND_COUNT];
static ev_kind_ref inputs[HANDS_BIND_COUNT];
static ev_instance instance;
static ev_subsystem subsystem;
static uint32_t now_s;
static bool clock_unknown;
static uint32_t process_s;
static kit_blob blobs[KIT_BLOBS];
static uint32_t next_blob;
static char sent[HANDS_KIT_BLOB_ROOM];
static uint32_t sent_bytes;
static uint64_t stepped;

static int64_t now_us(void) {
    return clock_unknown ? INT64_MIN : (int64_t)now_s * KIT_MICROS;
}

static const unsigned char *blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    for (uint32_t index = 0; index < KIT_BLOBS; index++) {
        if (blobs[index].bytes == 0 || memcmp(blobs[index].hash, hash, sizeof blobs[index].hash) != 0) continue;
        *bytes = blobs[index].bytes;
        return (const unsigned char *)blobs[index].text;
    }
    return NULL;
}

void hands_kit_keep(const uint8_t hash[LANDING_DIGEST_BYTES], core_str_t text) {
    kit_blob *blob = &blobs[next_blob % KIT_BLOBS];
    if (text.len > sizeof blob->text) return;
    next_blob++;
    memcpy(blob->hash, hash, sizeof blob->hash);
    memcpy(blob->text, text.ptr, text.len);
    blob->bytes = text.len & UINT32_MAX;
}

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    uint32_t bytes = 0;
    const hands_book *book = evtest_state(bench, "landing.hands", &bytes);
    (void)context;
    clockwake_need need = hands_need(&book->desk, time_known ? now_us() : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static void bind_all(void) {
    uint16_t used = 0;
    for (uint16_t slot = 0; slot < HANDS_BIND_COUNT; slot++) {
        uint16_t kind = KIT_BASE;
        kind += slot;
        binds[slot] = (ev_bind){.slot = slot, .kind = kind};
        if (slot == HANDS_BIND_CLOCK_WAKE || slot == HANDS_BIND_BLOB_PART) continue;
        inputs[used] = (ev_kind_ref){.kind = kind, .entry = entries[slot]};
        used++;
    }
    instance = (ev_instance){.module = &hands_module, .state = &state, .initial = &initial, .state_bytes = sizeof state,
                             .binds = binds, .bind_count = HANDS_BIND_COUNT};
    subsystem = (ev_subsystem){.name = "line", .catalog = &catalog, .instances = &instance, .instance_count = 1};
}

bool hands_kit_open(void) {
    evwire_report report;
    bind_all();
    evtest_config config = {.system_name = "landing", .subsystem = &subsystem, .module = "landing.hands", .area = area,
                            .area_bytes = sizeof area, .scratch = &scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_need_config need = {.need = need_now, .wake_selector = "landing.hands", .wake_offset = offsetof(hands_book, desk.wake_s),
                               .tick_kind = KIT_BASE + HANDS_BIND_CLOCK_TICK, .wake_kind = KIT_BASE + HANDS_BIND_CLOCK_WAKE,
                               .posters = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = KIT_STEP, .inputs = inputs,
                               .input_count = HANDS_BIND_COUNT - 2, .blobs = blob_of, .need = &need};
    now_s = KIT_START_S;
    clock_unknown = false;
    process_s = 0;
    initial.projects.rows[0].project = 1;
    initial.projects.rows[1].project = 2;
    sent_bytes = 0;
    memset(blobs, 0, sizeof blobs);
    return evtest_kit_open(&kit, &config, &extra, &report) == EVTEST_OK && hands_kit_start(1);
}

const hands_book *hands_kit_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "landing.hands", &bytes);
}

const hands_order *hands_kit_order(uint64_t order) {
    return hands_find(&hands_kit_book()->desk, order);
}

static void take_part(const unsigned char *payload) {
    io_blob_part part;
    memcpy(&part, payload, sizeof part);
    if (part.index == 0) sent_bytes = 0;
    if (part.bytes > sizeof sent - sent_bytes) return;
    memcpy(sent + sent_bytes, payload + sizeof part, part.bytes);
    sent_bytes += part.bytes;
}

static bool outputs_are_sound(void) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind < KIT_BASE) return false;
        uint32_t bind = head.kind - KIT_BASE;
        if (bind == HANDS_BIND_BLOB_PART) take_part(payload);
        if (bind >= KIT_LANDING_KINDS) continue;
        if (!landing_sound(entries[bind], (ev_bytes){.bytes = payload, .len = head.len})) return false;
    }
    return true;
}

evtest_rc hands_kit_step(uint16_t bind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = binds[bind].kind, .len = bytes, .payload = payload, .time_us = now_us()};
    stepped = evtest_next_seq(&kit.bench);
    evtest_rc code = evtest_kit_step(&kit, &event);
    return code == EVTEST_OK && !outputs_are_sound() ? EVTEST_OUTPUT : code;
}

bool hands_kit_start(uint64_t starts) {
    process_s = 0;
    return evtest_kit_start(&kit, starts, now_us()) == EVTEST_OK && outputs_are_sound();
}

bool hands_kit_start_without(uint64_t starts, uint32_t project) {
    initial.projects.rows[0].project = project == 1 ? 0 : 1;
    initial.projects.rows[1].project = project == 2 ? 0 : 2;
    return evtest_kit_refold(&kit) == EVTEST_OK && hands_kit_start(starts);
}

void hands_kit_clock(int32_t seconds) {
    now_s += (uint32_t)seconds;
}

void hands_kit_clock_known(bool known) {
    clock_unknown = !known;
}

bool hands_kit_tick(uint32_t seconds) {
    now_s += seconds;
    process_s += seconds;
    clock_tick event = {.at_s = process_s};
    return hands_kit_step(HANDS_BIND_CLOCK_TICK, &event, sizeof event) == EVTEST_OK;
}

bool hands_kit_folds_again(void) {
    memcpy(&saved, hands_kit_book(), sizeof saved);
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(hands_kit_book(), &saved, sizeof saved) == 0;
}

uint64_t hands_kit_seq(void) {
    return stepped;
}

static const unsigned char *find_output(uint16_t bind, uint32_t which, ev_head *head) {
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, head, &payload) || head->kind != KIT_BASE + bind) continue;
        if (seen == which) return payload;
        seen++;
    }
    return NULL;
}

uint32_t hands_kit_count(uint16_t bind) {
    ev_head head;
    uint32_t count = 0;
    while (find_output(bind, count, &head) != NULL) count++;
    return count;
}

bool hands_kit_out(uint16_t bind, uint32_t which, void *event, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = find_output(bind, which, &head);
    memset(event, 0, bytes);
    if (payload == NULL || head.len < bytes) return false;
    memcpy(event, payload, bytes);
    return true;
}

ev_bytes hands_kit_tail(uint16_t bind, uint32_t which, uint32_t fixed) {
    ev_head head;
    const unsigned char *payload = find_output(bind, which, &head);
    if (payload == NULL || head.len < fixed) return (ev_bytes){0};
    return (ev_bytes){.bytes = payload + fixed, .len = head.len - fixed};
}

core_str_t hands_kit_text(void) {
    return (core_str_t){sent, sent_bytes};
}

bool hands_kit_store(uint64_t order, uint8_t outcome) {
    io_blob_stored event = {.stream = order, .bytes = sent_bytes, .system = 1, .source = IO_SOURCE_PARTS, .outcome = outcome};
    if (outcome == IO_STORED_OK && !sha256_of(sent, sent_bytes, event.hash)) return false;
    return hands_kit_step(HANDS_BIND_BLOB_STORED, &event, sizeof event) == EVTEST_OK;
}
