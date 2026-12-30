#ifndef APPS_FACTORY_PROJECTS_SRC_PROJECTS_INNER_H
#define APPS_FACTORY_PROJECTS_SRC_PROJECTS_INNER_H

#include "apps/factory/projects/projects.h"

enum { PROJECTS_KEYS = 14, PROJECTS_KEY_NUMBER = 0 };

typedef enum projects_key_index {
    PROJECTS_NAME = 1,
    PROJECTS_REPOSITORY,
    PROJECTS_BRANCH,
    PROJECTS_LABEL,
    PROJECTS_IMAGE,
    PROJECTS_CHECKS,
    PROJECTS_STARTS,
    PROJECTS_RELEASE,
    PROJECTS_STATE,
    PROJECTS_GATE_REPOSITORY,
    PROJECTS_GATE_BRANCH,
    PROJECTS_TOOLS,
    PROJECTS_PEOPLE
} projects_key_index;

typedef struct projects_word {
    const char *word;
    uint32_t value;
} projects_word;

typedef struct projects_key {
    const char *name;
    const char *rule;
    bool (*sound)(const char *text);
    const projects_word *words;
    uint32_t place;
    uint32_t room;
    bool needed;
    uint8_t reserved[7];
} projects_key;

extern const projects_key projects_keys[PROJECTS_KEYS];

__attribute__((warn_unused_result)) bool projects_put(projects_row *row, const projects_key *key, core_str_t value);
__attribute__((warn_unused_result)) bool projects_same(const char *first, const char *second);

#endif
