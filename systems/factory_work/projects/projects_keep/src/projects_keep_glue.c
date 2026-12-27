#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/projects/projects_keep/src/projects_keep_glue.h"

static void projects_keep_book_thunk_set(void *state, const ev_head *head, const unsigned char *payload) {
    project_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    projects_keep_book_on_set(state, head, &event, tail);
}

static void projects_keep_book_thunk_held(void *state, const ev_head *head, const unsigned char *payload) {
    project_held event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    projects_keep_book_on_held(state, head, &event, tail);
}

static const ev_fold projects_keep_book_folds[] = {
    {.kind = PROJECTS_SET, .least = sizeof(project_set), .entry = &project_set_entry, .fold = projects_keep_book_thunk_set},
    {.kind = PROJECTS_HELD, .least = sizeof(project_held), .entry = &project_held_entry,
     .fold = projects_keep_book_thunk_held},
};

static const ev_selector projects_keep_selectors[] = {
    {.name = "projects.book", .offset = offsetof(projects_keep_state, book), .bytes = sizeof(project_book),
     .folds = projects_keep_book_folds, .fold_count = sizeof projects_keep_book_folds / sizeof projects_keep_book_folds[0]},
};

const ev_module projects_keep_module = {
    .name = "projects.keep",
    .selectors = projects_keep_selectors,
    .selector_count = sizeof projects_keep_selectors / sizeof projects_keep_selectors[0],
    .state_bytes = sizeof(projects_keep_state),
};
