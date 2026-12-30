#ifndef APPS_FACTORY_PROJECTS_PROJECTS_H
#define APPS_FACTORY_PROJECTS_PROJECTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/project/catalog/project_catalog.h"

enum {
    PROJECTS_MOST = 5,
    PROJECTS_FIRST = 1,
    PROJECTS_FILE_MOST = 8192,
    PROJECTS_PATH_MOST = 256,
    PROJECTS_IMAGE_MOST = 256,
    PROJECTS_PEOPLE_MOST = 319
};

typedef struct projects_row {
    uint32_t number;
    uint8_t state;
    uint8_t starts;
    uint8_t release;
    uint8_t reserved;
    char name[PROJECT_NAME_MOST + 1];
    char repository[PROJECT_REPOSITORY_MOST + 1];
    char branch[PROJECT_BRANCH_MOST + 1];
    char label[PROJECT_LABEL_MOST + 1];
    char gate_repository[PROJECT_REPOSITORY_MOST + 1];
    char gate_branch[PROJECT_BRANCH_MOST + 1];
    char image[PROJECTS_IMAGE_MOST + 1];
    char tools[PROJECTS_PATH_MOST + 1];
    char checks[PROJECTS_PATH_MOST + 1];
    char people[PROJECTS_PEOPLE_MOST + 1];
} projects_row;

typedef struct projects_list {
    uint32_t count;
    projects_row rows[PROJECTS_MOST];
} projects_list;

extern const char projects_file[];

__attribute__((warn_unused_result)) bool projects_read(core_str_t bytes, projects_list *list, core_buf_t *why);
__attribute__((warn_unused_result)) const projects_row *projects_find(const projects_list *list, uint32_t number);

#endif
