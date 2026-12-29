#ifndef LIB_MOD_SCREENBOOK_TESTS_SCREENBOOK_SHELF_H
#define LIB_MOD_SCREENBOOK_TESTS_SCREENBOOK_SHELF_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/screenbook/screenbook.h"
#include "lib/rt/evtest/evtest.h"

enum { SHELF_SCOPE = 1, SHELF_TRIED = 4096, SHELF_KEPT = 4097, SHELF_DROPPED = 4098, SHELF_OWNER = 11, SHELF_HELPER = 12 };

extern const int64_t shelf_t0;

typedef struct shelf_words {
    const char *name;
    const char *reason;
    const char *text;
} shelf_words;

__attribute__((warn_unused_result)) bool shelf_open(void);
__attribute__((warn_unused_result)) evtest_kit *shelf_kit(void);
__attribute__((warn_unused_result)) const screenbook_book *shelf_book(void);
__attribute__((warn_unused_result)) bool shelf_same_again(void);

__attribute__((warn_unused_result)) uint32_t shelf_put(unsigned char *payload, const void *event, uint32_t bytes, const shelf_words *words);
__attribute__((warn_unused_result)) bool shelf_tried(const screenbook_tried *event, const shelf_words *words);
__attribute__((warn_unused_result)) bool shelf_kept(const screenbook_kept *event, const shelf_words *words);
__attribute__((warn_unused_result)) bool shelf_dropped(const screenbook_dropped *event, const shelf_words *words);

__attribute__((warn_unused_result)) uint32_t shelf_try(uint8_t kind, const char *name, const char *text);
__attribute__((warn_unused_result)) bool shelf_keep(uint8_t kind, const char *name, uint32_t number);
__attribute__((warn_unused_result)) bool shelf_take_out(uint8_t kind, const char *name);
__attribute__((warn_unused_result)) bool shelf_forget(uint8_t kind, const char *name, uint32_t number);
__attribute__((warn_unused_result)) uint32_t shelf_number(uint8_t kind, const char *name);
__attribute__((warn_unused_result)) bool shelf_shows(uint8_t kind, const char *name, const char *text);

#endif
