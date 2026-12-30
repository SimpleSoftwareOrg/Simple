#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SCREENS_CLUB_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_ASK_SCREENS_CLUB_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendoc/screendoc.h"

enum { SCREENS_CLUB_ROOM_BYTES = 1213440 };

typedef struct screens_change {
    void *room;
    size_t room_bytes;
    const screenbook_book *book;
    core_str_t name;
    core_str_t text;
    uint8_t kind;
    bool back;
    uint8_t reserved[6];
} screens_change;

typedef bool (*screens_check_fn)(const screens_change *change, core_buf_t *why);
typedef bool (*screens_standard_fn)(uint8_t kind, core_str_t name, core_str_t *text);
typedef bool (*screens_standard_at_fn)(uint8_t kind, uint32_t index, core_str_t *name, core_str_t *text);

typedef struct screens_look {
    void *room;
    size_t room_bytes;
    const screenbook_book *book;
    core_str_t today;
    core_str_t name;
    core_str_t text;
    uint32_t number;
    uint8_t kind;
    uint8_t reserved[3];
} screens_look;

typedef bool (*screens_address_fn)(const screens_look *look, core_buf_t *out);

typedef struct screens_club {
    screens_check_fn check;
    screens_standard_fn standard;
    screens_standard_at_fn standard_at;
    screens_address_fn address;
    const screendoc_rules *rules;
} screens_club;

extern const screens_club screens_of_the_club;

#endif
