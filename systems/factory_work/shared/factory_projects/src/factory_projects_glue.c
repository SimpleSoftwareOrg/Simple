#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/shared/factory_projects/src/factory_projects_glue.h"

static void factory_projects_book_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    project_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    factory_projects_book_on_set(state, head, &event, tail);
}

static void factory_projects_book_thunk_held(void *state, const ev_head *head, const unsigned char *payload) {
    project_held event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    factory_projects_book_on_held(state, head, &event, tail);
}

static const ev_fold factory_projects_book_folds[] = {
    {.kind = PROJECTS_SET, .least = sizeof(project_set), .entry = &project_set_entry, .fold = factory_projects_book_thunk_set},
    {.kind = PROJECTS_HELD, .least = sizeof(project_held), .entry = &project_held_entry,
     .fold = factory_projects_book_thunk_held},
};

static const ev_selector factory_projects_selectors[] = {
    {.name = "factory.projects", .offset = offsetof(factory_projects_state, book), .bytes = sizeof(project_book),
     .folds = factory_projects_book_folds, .fold_count = sizeof factory_projects_book_folds / sizeof factory_projects_book_folds[0]},
};

const ev_module factory_projects_module = {
    .name = "factory.projects",
    .selectors = factory_projects_selectors,
    .selector_count = sizeof factory_projects_selectors / sizeof factory_projects_selectors[0],
    .state_bytes = sizeof(factory_projects_state),
};
