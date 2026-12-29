#ifndef LIB_FMT_VERWIRE_VERWIRE_H
#define LIB_FMT_VERWIRE_VERWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { VERWIRE_MOST_BYTES = 1048576, VERWIRE_HEAD_BYTES = 24, VERWIRE_DIGEST_BYTES = 32, VERWIRE_SYSTEM_BYTES = 47 };

typedef enum {
    VERWIRE_NO_TYPE = 0,
    VERWIRE_HELLO,
    VERWIRE_FEED,
    VERWIRE_STEP,
    VERWIRE_CLOSED,
    VERWIRE_ASK,
    VERWIRE_ANSWER,
    VERWIRE_DIFFERS,
    VERWIRE_FIGURES,
    VERWIRE_BYE,
    VERWIRE_TYPES
} verwire_type;

typedef enum { VERWIRE_NO_VERDICT = 0, VERWIRE_SAME, VERWIRE_WANTED, VERWIRE_WRONG, VERWIRE_REFUSED, VERWIRE_NOT_READY } verwire_verdict;

typedef enum { VERWIRE_NO_FAREWELL = 0, VERWIRE_DONE, VERWIRE_NOT_STORED, VERWIRE_BROKEN, VERWIRE_OTHER_CONTRACT } verwire_farewell;

typedef enum { VERWIRE_MORE = 0, VERWIRE_READ, VERWIRE_ENDED } verwire_state;

typedef enum {
    VERWIRE_OK = 0,
    VERWIRE_BAD_ARGUMENT,
    VERWIRE_CUT,
    VERWIRE_TOO_LONG,
    VERWIRE_UNKNOWN_TYPE,
    VERWIRE_BAD_LENGTH,
    VERWIRE_BAD_NUMBER,
    VERWIRE_BAD_SUM,
    VERWIRE_BAD_VALUE
} verwire_reason;

typedef struct verwire_hello {
    uint32_t contract;
    uint32_t zero;
    uint8_t old_digest[VERWIRE_DIGEST_BYTES];
    uint8_t new_digest[VERWIRE_DIGEST_BYTES];
} verwire_hello;

typedef struct verwire_place {
    uint64_t offset;
    uint64_t group;
    uint32_t sum;
    uint32_t zero;
} verwire_place;

typedef struct verwire_ask {
    uint64_t wait_us;
} verwire_ask;

typedef struct verwire_answer {
    uint64_t old_ns;
    uint64_t new_ns;
    uint32_t verdict;
    uint32_t due;
} verwire_answer;

typedef struct verwire_differs {
    uint64_t old_value;
    uint64_t new_value;
    uint16_t kind;
    uint16_t field;
    uint32_t zero;
} verwire_differs;

typedef struct verwire_figures {
    uint64_t steps;
    uint64_t due;
    uint64_t wanted;
    uint64_t wrong;
    uint64_t old_ns;
    uint64_t new_ns;
    uint64_t processor_us;
    uint64_t memory_bytes;
    uint64_t errors;
} verwire_figures;

typedef struct verwire_bye {
    uint32_t farewell;
    uint32_t zero;
} verwire_bye;

typedef struct verwire_body {
    verwire_hello hello;
    verwire_place place;
    verwire_ask ask;
    verwire_answer answer;
    verwire_differs differs;
    verwire_figures figures;
    verwire_bye bye;
} verwire_body;

typedef struct verwire_message {
    verwire_type type;
    uint64_t number;
    verwire_body body;
    const uint8_t *tail;
    uint32_t tail_bytes;
} verwire_message;

typedef struct verwire_taken {
    verwire_state state;
    verwire_reason reason;
    uint32_t bytes;
} verwire_taken;

__attribute__((warn_unused_result)) uint32_t verwire_bytes(verwire_type type, uint32_t tail_bytes);
__attribute__((warn_unused_result)) uint32_t verwire_write(const verwire_message *message, uint8_t *into, uint32_t room);
__attribute__((warn_unused_result)) verwire_taken verwire_read(const uint8_t *bytes, size_t length, bool closed, verwire_message *message);

#endif
