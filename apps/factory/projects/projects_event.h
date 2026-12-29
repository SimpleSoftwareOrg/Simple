#ifndef APPS_FACTORY_PROJECTS_PROJECTS_EVENT_H
#define APPS_FACTORY_PROJECTS_PROJECTS_EVENT_H

#include <stdint.h>

#include "apps/factory/projects/projects.h"
#include "lib/base/core/buf.h"
#include "lib/mod/project/catalog/project_book.h"

typedef enum projects_verdict { PROJECTS_SAME = 0, PROJECTS_WRITE, PROJECTS_REFUSED } projects_verdict;

enum { PROJECTS_WRITTEN_BYTES = 2560 };

typedef struct projects_event {
    project_set facts;
    char tail[PROJECT_TAIL_MOST];
    uint32_t tail_bytes;
    uint32_t reserved;
    char written[PROJECTS_WRITTEN_BYTES];
} projects_event;

typedef struct projects_ask {
    const projects_list *list;
    const project_book *book;
    uint32_t place;
    uint32_t reserved;
} projects_ask;

__attribute__((warn_unused_result)) projects_verdict projects_event_at(const projects_ask *ask, projects_event *event, core_buf_t *why);

#endif
