#ifndef LIB_RT_EVSAVED_TESTS_EVSAVED_KIT_H
#define LIB_RT_EVSAVED_TESTS_EVSAVED_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evsaved/evsaved.h"
#include "lib/sim/simfs/simfs.h"

enum {
    EVSAVED_KIT_IMAGE_BYTES = 65536,
    EVSAVED_KIT_WINDOW = 4096,
    EVSAVED_KIT_SMALL_BYTES = 240,
    EVSAVED_KIT_THREE_BYTES = 5480,
    EVSAVED_KIT_THREE = 3,
    EVSAVED_KIT_LONG_BYTES = 5000,
    EVSAVED_KIT_OFFSET = 4096,
    EVSAVED_KIT_GROUP = 7,
    EVSAVED_KIT_GROUP_CRC = 0x01020304,
    EVSAVED_KIT_RECORDS = 99
};

typedef struct evsaved_kit_verdict {
    bool usable;
    uint64_t group;
    uint32_t parts;
    evsaved_input found[EVSAVED_PARTS_MOST];
} evsaved_kit_verdict;

bool evsaved_kit_start(void);
simfs_t *evsaved_kit_disk(void);
bool evsaved_kit_fault(simfs_fault_kind_t kind, uint64_t arg);
bool evsaved_kit_reader(evsaved *saved, uint32_t window_bytes);
evsaved_rc evsaved_kit_look(evsaved *saved, uint32_t key_first, evsaved_head *found);

unsigned char *evsaved_kit_image(void);
uint32_t evsaved_kit_load(uint32_t file);
bool evsaved_kit_store(uint32_t file, uint32_t count);
void evsaved_kit_lay(uint32_t place, uint64_t value, uint32_t width);
void evsaved_kit_seal(uint32_t count);
uint64_t evsaved_kit_group_in(uint32_t file);

evsaved_head evsaved_kit_head(uint64_t group, uint32_t parts, uint32_t key_first);
const evsaved_input *evsaved_kit_small(void);
const evsaved_input *evsaved_kit_three(void);
evsaved_rc evsaved_kit_put(evsaved *saved, const evsaved_input *part);
evsaved_rc evsaved_kit_finish(evsaved *saved);
evsaved_rc evsaved_kit_write(evsaved *saved, const evsaved_head *head, const evsaved_input *parts);
evsaved_rc evsaved_kit_save(evsaved *saved, uint64_t group, uint32_t key_first);
bool evsaved_kit_make_small(void);
bool evsaved_kit_make_three(void);
bool evsaved_kit_holds(evsaved *saved, const evsaved_input *part);
bool evsaved_kit_holds_three(evsaved *saved);

uint64_t evsaved_kit_number(const unsigned char *bytes, uint32_t width);
uint32_t evsaved_kit_sum(const unsigned char *bytes, uint32_t count);
const evsaved_kit_verdict *evsaved_kit_judge(uint32_t count, const unsigned char *key);

#endif
