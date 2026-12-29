#ifndef LIB_VIEW_SCREENFILE_SRC_SCREENFILE_INTERNAL_H
#define LIB_VIEW_SCREENFILE_SRC_SCREENFILE_INTERNAL_H

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screenfile/screenfile.h"

enum { SCREENFILE_CALMS = 6, SCREENFILE_PATH_BYTES = 96, SCREENFILE_TITLE_BYTES = 40, SCREENFILE_SAYS_BYTES = 80, SCREENFILE_WORDS_BYTES = 200 };

typedef struct screenfile_work {
    const screenfile_desk *desk;
    char path[SCREENFILE_PATH_BYTES];
    bool good;
    uint8_t reserved[7];
} screenfile_work;

typedef struct screenfile_field {
    const char *key;
    size_t most;
    bool needed;
    uint8_t reserved[7];
} screenfile_field;

void screenfile_at(screenfile_work *work, const char *list, size_t index);
void screenfile_say(screenfile_work *work, const char *key, const char *words);
__attribute__((warn_unused_result)) const json_value_t *screenfile_get(const json_value_t *object, const char *key);
__attribute__((warn_unused_result)) core_str_t screenfile_text(const json_value_t *value);
__attribute__((warn_unused_result)) const char *screenfile_kept(screenfile_work *work, core_str_t text);
__attribute__((warn_unused_result)) const char *screenfile_word(screenfile_work *work, const json_value_t *object, screenfile_field field);
__attribute__((warn_unused_result)) bool screenfile_flag(screenfile_work *work, const json_value_t *object, const char *key);
__attribute__((warn_unused_result)) uint32_t screenfile_count(screenfile_work *work, const json_value_t *object, const char *key, uint32_t most);
__attribute__((warn_unused_result)) const json_value_t *screenfile_list(screenfile_work *work, const json_value_t *object, const char *key, size_t most);
void screenfile_keys(screenfile_work *work, const json_value_t *object, const char *known);
__attribute__((warn_unused_result)) void *screenfile_room(screenfile_work *work, size_t bytes, size_t align);
void screenfile_need(screenfile_work *work, const json_value_t *object, screenblock_need *need);
__attribute__((warn_unused_result)) const json_value_t *screenfile_open(screenfile_work *work, core_str_t name, core_str_t text);

__attribute__((warn_unused_result)) const face_look *screenfile_look_of(const screenfile_program *program, core_str_t read);
void screenfile_settings(screenfile_work *work, const json_value_t *root, screenfile_block *block);
void screenfile_sources(screenfile_work *work, const json_value_t *root, screenfile_block *block);
void screenfile_words(screenfile_work *work, const json_value_t *root, screenfile_block *block);
void screenfile_calms_read(screenfile_work *work, const json_value_t *given, const screenblock_row *row, screenfile_calms *calms);
__attribute__((warn_unused_result)) const char *screenfile_document(screenfile_work *work, const json_value_t *root, uint32_t form);

#endif
