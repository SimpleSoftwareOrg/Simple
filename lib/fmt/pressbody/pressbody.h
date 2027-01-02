#ifndef LIB_FMT_PRESSBODY_PRESSBODY_H
#define LIB_FMT_PRESSBODY_PRESSBODY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    PRESSBODY_TAP_MIN = 1,
    PRESSBODY_TAP_MAX = 48,
    PRESSBODY_THING_MAX = 64,
    PRESSBODY_SEEN_MAX = 64,
    PRESSBODY_NUMBER_HEX = 32,
    PRESSBODY_NUMBER_BYTES = 16,
    PRESSBODY_WHO_HEX = 16,
    PRESSBODY_WHO_BYTES = 8,
    PRESSBODY_FIELDS_MAX = 16384
};

typedef enum pressbody_form {
    PRESSBODY_NONE = 0,
    PRESSBODY_TAP,
    PRESSBODY_YES,
    PRESSBODY_NO,
    PRESSBODY_NEXT,
    PRESSBODY_FILLED
} pressbody_form;

typedef struct pressbody {
    uint8_t form;
    uint8_t tap_len;
    uint8_t thing_len;
    uint8_t seen_len;
    uint8_t number[PRESSBODY_NUMBER_BYTES];
    uint8_t who[PRESSBODY_WHO_BYTES];
    uint8_t has_who;
    char tap[PRESSBODY_TAP_MAX];
    char thing[PRESSBODY_THING_MAX];
    char seen[PRESSBODY_SEEN_MAX];
    char fields[PRESSBODY_FIELDS_MAX];
    uint16_t fields_len;
} pressbody;

__attribute__((warn_unused_result)) bool pressbody_parse(const unsigned char *bytes, size_t len, pressbody *out);

#endif
