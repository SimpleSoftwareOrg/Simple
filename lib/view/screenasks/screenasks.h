#ifndef LIB_VIEW_SCREENASKS_SCREENASKS_H
#define LIB_VIEW_SCREENASKS_SCREENASKS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    SCREENASKS_OPEN_MAX = 64,
    SCREENASKS_PERSON_MAX = 8,
    SCREENASKS_PARTS_MAX = 99,
    SCREENASKS_NUMBER_BYTES = 16,
    SCREENASKS_HASH_BYTES = 32,
    SCREENASKS_ARGUMENT_MAX = 128,
    SCREENASKS_WAIT_MS = 1500,
    SCREENASKS_LIFE_MS = 300000
};

typedef enum { SCREENASKS_UNSOUND = 0, SCREENASKS_FULL, SCREENASKS_OPENED } screenasks_opened;

typedef enum { SCREENASKS_GONE = 0, SCREENASKS_EARLY, SCREENASKS_DONE } screenasks_answer;

typedef struct screenasks_number {
    uint8_t bytes[SCREENASKS_NUMBER_BYTES];
} screenasks_number;

typedef struct screenasks_question {
    uint64_t person;
    uint32_t action;
    uint8_t part;
    uint8_t parts;
    bool offers_yes;
    uint8_t argument_bytes;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    uint8_t arguments[SCREENASKS_ARGUMENT_MAX];
} screenasks_question;

typedef struct screenasks_entry {
    screenasks_number number;
    screenasks_question question;
    uint64_t made;
    uint64_t since;
    uint64_t order;
} screenasks_entry;

typedef struct screenasks_book {
    screenasks_entry entries[SCREENASKS_OPEN_MAX];
    uint64_t order;
} screenasks_book;

typedef struct screenasks_press {
    screenasks_number number;
    uint64_t person;
    uint64_t now;
} screenasks_press;

__attribute__((warn_unused_result)) screenasks_opened screenasks_open(screenasks_book *book, const screenasks_question *question,
                                                                      const screenasks_number *number, uint64_t now);
__attribute__((warn_unused_result)) bool screenasks_look(const screenasks_book *book, const screenasks_press *press, screenasks_question *held);
__attribute__((warn_unused_result)) screenasks_answer screenasks_yes(screenasks_book *book, const screenasks_press *press, screenasks_question *held);
__attribute__((warn_unused_result)) screenasks_answer screenasks_next(screenasks_book *book, const screenasks_press *press, const screenasks_number *fresh,
                                                                      screenasks_question *held);
__attribute__((warn_unused_result)) screenasks_answer screenasks_no(screenasks_book *book, const screenasks_press *press, screenasks_question *held);
void screenasks_close(screenasks_book *book, const screenasks_press *press);

#endif
