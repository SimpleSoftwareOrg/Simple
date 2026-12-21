#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/tests/fixture.h"
#include "lib/mod/io/catalog/io_catalog.h"

fixture_book_t fixture_book;

static void fixture_fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book_t *book = state;
    (void)head;
    if (payload != NULL) book->starts++;
}

static void fixture_record_hook(fixture_book_t *book, const unsigned char *payload) {
    memcpy(&book->last_hook, payload, sizeof book->last_hook);
    if (book->history_hook_count < FIXTURE_HISTORY_ROWS) {
        memcpy(&book->history_hooks[book->history_hook_count], payload, sizeof book->last_hook);
        if (book->history_log_count < FIXTURE_HISTORY_EVENTS) {
            fixture_history_event_t *event = &book->history_log[book->history_log_count];
            event->kind = FIXTURE_HISTORY_HOOK;
            event->index = book->history_hook_count;
            book->history_log_count++;
        }
    }
    book->history_hook_count++;
    book->hooks++;
}

static void fixture_record_stored(fixture_book_t *book, const unsigned char *payload) {
    memcpy(&book->last_stored, payload, sizeof book->last_stored);
    if (book->history_stored_count < FIXTURE_HISTORY_ROWS) {
        memcpy(&book->history_storings[book->history_stored_count], payload, sizeof book->last_stored);
        if (book->history_log_count < FIXTURE_HISTORY_EVENTS) {
            fixture_history_event_t *event = &book->history_log[book->history_log_count];
            event->kind = FIXTURE_HISTORY_STORED;
            event->index = book->history_stored_count;
            book->history_log_count++;
        }
    }
    book->history_stored_count++;
    book->stored++;
}

static void fixture_fold_hook(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book_t *book = state;
    (void)head;
    fixture_record_hook(book, payload);
}

static void fixture_fold_stored(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_book_t *book = state;
    (void)head;
    fixture_record_stored(book, payload);
}

static const ev_fold fixture_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = fixture_fold_started},
    {.kind = FIXTURE_KIND_HOOK, .least = sizeof(hooks_received), .entry = &hooks_received_entry,
     .fold = fixture_fold_hook},
    {.kind = FIXTURE_KIND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = fixture_fold_stored},
};

static const ev_selector fixture_selectors[] = {
    {.name = "recorder.book", .offset = 0, .bytes = sizeof(fixture_book_t), .folds = fixture_folds,
     .fold_count = sizeof fixture_folds / sizeof fixture_folds[0]},
};

static const ev_module fixture_module = {
    .name = "recorder.keeper", .selectors = fixture_selectors,
    .selector_count = sizeof fixture_selectors / sizeof fixture_selectors[0], .state_bytes = sizeof(fixture_book_t)};

static const ev_instance fixture_instances[] = {
    {.module = &fixture_module, .state = &fixture_book, .state_bytes = sizeof fixture_book}};

static const ev_entry *const fixture_entries[] = {&hooks_received_entry, &io_blob_stored_entry};
static const ev_catalog *const fixture_libraries[] = {&hooks_library, &io_library};
static const ev_catalog fixture_catalog = {
    .name = "fixture.recorder", .scope = 1, .entries = fixture_entries,
    .entry_count = sizeof fixture_entries / sizeof fixture_entries[0], .libraries = fixture_libraries,
    .library_count = sizeof fixture_libraries / sizeof fixture_libraries[0]};

static const ev_subsystem fixture_subsystems[] = {
    {.name = "recorder", .catalog = &fixture_catalog, .instances = fixture_instances,
     .instance_count = sizeof fixture_instances / sizeof fixture_instances[0]}};

static const ev_kind_ref fixture_inputs[] = {
    {.kind = FIXTURE_KIND_HOOK, .entry = &hooks_received_entry},
    {.kind = FIXTURE_KIND_STORED, .entry = &io_blob_stored_entry},
};

static const ev_system fixture_system = {
    .name = "hooks", .subsystems = fixture_subsystems,
    .subsystem_count = sizeof fixture_subsystems / sizeof fixture_subsystems[0],
    .inputs = fixture_inputs, .input_count = sizeof fixture_inputs / sizeof fixture_inputs[0],
    .step_bytes = EV_MAX_EVENT_BYTES + 4096, .inbox_bytes = 16384, .inbox_inputs = 4};

static const ev_system *const fixture_systems[] = {&fixture_system};

const ev_application fixture_application = {
    .name = "fixture", .systems = fixture_systems, .system_count = 1};
