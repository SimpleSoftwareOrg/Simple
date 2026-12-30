#ifndef LIB_VIEW_BLOCKPAGE_TESTS_BLOCKPAGE_KIT_H
#define LIB_VIEW_BLOCKPAGE_TESTS_BLOCKPAGE_KIT_H

#include "lib/view/blockpage/blockpage.h"

enum { BLOCKPAGE_KIT_BLOCKS = BLOCKPAGE_BLOCKS + 1, BLOCKPAGE_KIT_ENTRIES = BLOCKPAGE_ENTRIES + 1, BLOCKPAGE_KIT_NOTES = BLOCKPAGE_NOTES + 1 };

typedef struct blockpage_kit {
    blockpage_page page;
    blockpage_block blocks[BLOCKPAGE_KIT_BLOCKS];
    const char *documents[BLOCKPAGE_KIT_BLOCKS];
    const char *units[BLOCKPAGE_KIT_BLOCKS];
    uint32_t counts[BLOCKPAGE_KIT_BLOCKS];
    uint32_t denied;
    blockpage_entry entries[BLOCKPAGE_KIT_ENTRIES];
    blockpage_note notes[BLOCKPAGE_KIT_NOTES];
    screenframe_source rows;
    const char *unit;
    const char *lines;
    const json_value_t *data;
    const json_value_t *parts;
    blockpage_end end;
    screenframe_room room;
    uint32_t count;
    uint32_t turns;
    uint32_t folds;
    uint32_t puts;
    uint32_t changed;
    uint8_t reserved[4];
} blockpage_kit;

__attribute__((warn_unused_result)) blockpage_kit *blockpage_kit_begin(uint32_t blocks);
__attribute__((warn_unused_result)) blockpage *blockpage_kit_build(void);
__attribute__((warn_unused_result)) bool blockpage_kit_put(blockpage_kit *kit, uint32_t index);
__attribute__((warn_unused_result)) bool blockpage_kit_close(blockpage_kit *kit);
__attribute__((warn_unused_result)) bool blockpage_kit_write(blockpage_kit *kit);
__attribute__((warn_unused_result)) bool blockpage_kit_finish(blockpage_kit *kit, const char *parts, const char *data, bool foot);
__attribute__((warn_unused_result)) const json_value_t *blockpage_kit_part(const blockpage_kit *kit, const char *name);
__attribute__((warn_unused_result)) core_str_t blockpage_kit_setting(const blockpage_kit *kit, const char *name, const char *key);
__attribute__((warn_unused_result)) const json_value_t *blockpage_kit_at(const blockpage_kit *kit, const char *path);
__attribute__((warn_unused_result)) const char *blockpage_kit_words(const blockpage_kit *kit, const char *path);
__attribute__((warn_unused_result)) bool blockpage_kit_shows(const blockpage_kit *kit, const char *text);
__attribute__((warn_unused_result)) const char *blockpage_kit_children(const blockpage_kit *kit, const char *name);
__attribute__((warn_unused_result)) const char *blockpage_kit_stamp(void);

extern const char blockpage_kit_one[];
extern const char blockpage_kit_two[];

#endif
