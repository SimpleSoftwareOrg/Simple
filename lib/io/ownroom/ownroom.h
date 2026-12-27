#ifndef LIB_IO_OWNROOM_OWNROOM_H
#define LIB_IO_OWNROOM_OWNROOM_H

#include <stdbool.h>
#include <stdint.h>

enum { OWNROOM_PATH_BYTES = 1000, OWNROOM_NAME_BYTES = 128 };

typedef struct ownroom {
    bool is_open;
    int32_t base;
    int32_t folder;
    char name[OWNROOM_NAME_BYTES];
    char path[OWNROOM_PATH_BYTES + 1];
} ownroom;

bool ownroom_open(ownroom *room, const char *base, const char *head);
bool ownroom_stands(const ownroom *room);
bool ownroom_clear(const ownroom *room);
void ownroom_end(ownroom *room);

#endif
