#ifndef LIB_RT_EVINBOX_EVINBOX_H
#define LIB_RT_EVINBOX_EVINBOX_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evplan/evplan.h"

typedef enum { EVINBOX_OK = 0, EVINBOX_ARG, EVINBOX_NOT_INPUT, EVINBOX_INVALID, EVINBOX_FULL } evinbox_rc;

typedef struct evinbox_entry {
    uint16_t kind;
    uint32_t len;
    const unsigned char *payload;
} evinbox_entry;

typedef struct evinbox {
    const evplan *plan;
    uint16_t system;
    unsigned char *bytes;
    uint32_t cap;
    uint32_t first;
    uint32_t end;
    uint32_t entries;
    uint32_t max_entries;
    bool inbox_next;
} evinbox;

__attribute__((warn_unused_result)) bool evinbox_init(evinbox *inbox, const evplan *plan, uint16_t system, unsigned char *bytes);
__attribute__((warn_unused_result)) evinbox_rc evinbox_push(evinbox *inbox, const evinbox_entry *entry);
__attribute__((warn_unused_result)) bool evinbox_peek(const evinbox *inbox, evinbox_entry *entry);
void evinbox_take(evinbox *inbox);
void evinbox_link_taken(evinbox *inbox);
__attribute__((warn_unused_result)) bool evinbox_first(const evinbox *inbox, bool link_ready);
__attribute__((warn_unused_result)) uint32_t evinbox_count(const evinbox *inbox);
void evinbox_clear(evinbox *inbox);
__attribute__((warn_unused_result)) bool evinbox_sound(const evinbox *inbox);

#endif
