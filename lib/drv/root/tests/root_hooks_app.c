#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/root/tests/root_hooks_app.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

enum {
    ROOT_HOOKS_APP_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    ROOT_HOOKS_APP_INBOX_BYTES = 16 * EV_MAX_EVENT_BYTES,
    ROOT_HOOKS_APP_INBOX_INPUTS = 4
};

static root_hooks_app_book root_hooks_app_state;
static const ev_system *root_hooks_app_systems[2];
static ev_application root_hooks_app_application;

static void root_hooks_app_fold_hook(void *state, const ev_head *head, const unsigned char *payload) {
    root_hooks_app_book *book = state;
    (void)head;
    memcpy(&book->last_hook, payload, sizeof book->last_hook);
    book->hooks++;
}

static void root_hooks_app_fold_stored(void *state, const ev_head *head, const unsigned char *payload) {
    root_hooks_app_book *book = state;
    (void)head;
    (void)payload;
    book->stored++;
}

static void root_hooks_app_on_hook(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_handler root_hooks_app_handlers[] = {
    {.kind = ROOT_HOOKS_APP_KIND_HOOK, .least = sizeof(hooks_received), .entry = &hooks_received_entry,
     .handle = root_hooks_app_on_hook},
    {.kind = ROOT_HOOKS_APP_KIND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = root_hooks_app_on_hook},
};

static const ev_fold root_hooks_app_folds[] = {
    {.kind = ROOT_HOOKS_APP_KIND_HOOK, .least = sizeof(hooks_received), .entry = &hooks_received_entry,
     .fold = root_hooks_app_fold_hook},
    {.kind = ROOT_HOOKS_APP_KIND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = root_hooks_app_fold_stored},
};

static const ev_selector root_hooks_app_selectors[] = {
    {.name = "hooks.book", .offset = 0, .bytes = sizeof(root_hooks_app_book), .folds = root_hooks_app_folds,
     .fold_count = sizeof root_hooks_app_folds / sizeof root_hooks_app_folds[0]},
};

static const ev_module root_hooks_app_module = {
    .name = "hooks.record", .handlers = root_hooks_app_handlers,
    .handler_count = sizeof root_hooks_app_handlers / sizeof root_hooks_app_handlers[0],
    .selectors = root_hooks_app_selectors,
    .selector_count = sizeof root_hooks_app_selectors / sizeof root_hooks_app_selectors[0],
    .state_bytes = sizeof(root_hooks_app_book)};

static const ev_instance root_hooks_app_instances[] = {
    {.module = &root_hooks_app_module, .state = &root_hooks_app_state, .state_bytes = sizeof(root_hooks_app_book)}};

static const ev_entry *const root_hooks_app_entries[] = {&hooks_received_entry, &io_blob_stored_entry};
static const ev_catalog *const root_hooks_app_libraries[] = {&hooks_library, &io_library};
static const ev_catalog root_hooks_app_catalog = {
    .name = "hooks.record", .scope = 1, .entries = root_hooks_app_entries,
    .entry_count = sizeof root_hooks_app_entries / sizeof root_hooks_app_entries[0],
    .libraries = root_hooks_app_libraries,
    .library_count = sizeof root_hooks_app_libraries / sizeof root_hooks_app_libraries[0]};

static const ev_subsystem root_hooks_app_subsystems[] = {
    {.name = "record", .catalog = &root_hooks_app_catalog, .instances = root_hooks_app_instances,
     .instance_count = sizeof root_hooks_app_instances / sizeof root_hooks_app_instances[0]}};

static const ev_kind_ref root_hooks_app_inputs[] = {
    {.kind = ROOT_HOOKS_APP_KIND_HOOK, .entry = &hooks_received_entry},
    {.kind = ROOT_HOOKS_APP_KIND_STORED, .entry = &io_blob_stored_entry},
};

static const ev_system root_hooks_app_system = {
    .name = "hookssys", .subsystems = root_hooks_app_subsystems,
    .subsystem_count = sizeof root_hooks_app_subsystems / sizeof root_hooks_app_subsystems[0],
    .inputs = root_hooks_app_inputs, .input_count = sizeof root_hooks_app_inputs / sizeof root_hooks_app_inputs[0],
    .step_bytes = ROOT_HOOKS_APP_STEP_BYTES, .inbox_bytes = ROOT_HOOKS_APP_INBOX_BYTES,
    .inbox_inputs = ROOT_HOOKS_APP_INBOX_INPUTS};

void root_hooks_app_reset(void) {
    memset(&root_hooks_app_state, 0, sizeof root_hooks_app_state);
}

const root_hooks_app_book *root_hooks_app_book_state(void) {
    return &root_hooks_app_state;
}

const ev_application *root_hooks_app_with_front(void) {
    root_hooks_app_systems[0] = fx_application.systems[0];
    root_hooks_app_systems[1] = &root_hooks_app_system;
    root_hooks_app_application = (ev_application){.name = "hooksroot", .systems = root_hooks_app_systems,
                                                  .system_count = 2};
    return &root_hooks_app_application;
}
