#ifndef LIB_EDGE_USEMARK_USEMARK_H
#define LIB_EDGE_USEMARK_USEMARK_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    USEMARK_VERSION = 1,
    USEMARK_KEY_BYTES = 32,
    USEMARK_MARK_BYTES = 8,
    USEMARK_SEAL_BYTES = 16,
    USEMARK_TICKET_BYTES = 40,
    USEMARK_TICKET_SIGNS = 2 * USEMARK_TICKET_BYTES,
    USEMARK_REFERENCE_BYTES = 32,
    USEMARK_DAY_LAST = 2932896
};

enum { USEMARK_OFF = 0, USEMARK_ASK = 1, USEMARK_ON = 2 };

enum { USEMARK_STAFF = 1, USEMARK_GUEST = 2 };

enum { USEMARK_USE = 1, USEMARK_TAPS = 2 };

typedef enum usemark_answer {
    USEMARK_OK = 0,
    USEMARK_NOT_ON = 1,
    USEMARK_NO_KEY = 2,
    USEMARK_BAD_FIELD = 3,
    USEMARK_BAD_SHAPE = 4,
    USEMARK_BAD_SEAL = 5
} usemark_answer;

typedef enum usemark_why {
    USEMARK_AS_SET = 0,
    USEMARK_UNKNOWN_CLASS = 1,
    USEMARK_UNKNOWN_WORD = 2,
    USEMARK_NO_LEGAL_CHECK = 3
} usemark_why;

typedef struct usemark_line {
    uint32_t checked_day;
    uint8_t word;
    uint8_t spare[3];
    uint8_t reference[USEMARK_REFERENCE_BYTES];
} usemark_line;

typedef struct usemark_settings {
    usemark_line staff;
    usemark_line guest;
} usemark_settings;

typedef struct usemark_switch {
    uint8_t word;
    uint8_t why;
} usemark_switch;

typedef struct usemark_wish {
    uint32_t person;
    uint32_t application;
    uint32_t day;
    uint32_t build;
    uint8_t person_class;
    uint8_t role;
    uint8_t sort;
    uint8_t word;
} usemark_wish;

typedef struct usemark_fields {
    uint32_t application;
    uint32_t day;
    uint32_t build;
    uint8_t person_class;
    uint8_t role;
    uint8_t sort;
    uint8_t spare;
    uint8_t mark[USEMARK_MARK_BYTES];
} usemark_fields;

__attribute__((warn_unused_result)) usemark_switch usemark_switch_of(const usemark_settings *settings, uint8_t person_class);

__attribute__((warn_unused_result)) usemark_answer usemark_ticket(const uint8_t key[USEMARK_KEY_BYTES], const usemark_wish *wish,
                                                                  char text[USEMARK_TICKET_SIGNS]);

__attribute__((warn_unused_result)) usemark_answer usemark_open(const uint8_t key[USEMARK_KEY_BYTES], core_str_t text, usemark_fields *fields);

#endif
