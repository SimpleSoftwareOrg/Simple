#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_SRC_KEYS_LOOK_PARTS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_SRC_KEYS_LOOK_PARTS_H

#include <stddef.h>

typedef struct keys_look_part {
    const char *name;
    const char *type;
    const char *key;
    const char *json;
} keys_look_part;

__attribute__((warn_unused_result)) const keys_look_part *keys_look_part_at(size_t index);

#endif
