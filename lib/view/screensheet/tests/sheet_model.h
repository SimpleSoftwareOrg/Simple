#ifndef LIB_VIEW_SCREENSHEET_TESTS_SHEET_MODEL_H
#define LIB_VIEW_SCREENSHEET_TESTS_SHEET_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SHEET_MODEL_ITEMS = 60, SHEET_MODEL_SHOWN = 40, SHEET_MODEL_LIST = 128, SHEET_MODEL_TEXT = 8192 };
enum { SHEET_MODEL_STANDARD = 0, SHEET_MODEL_CLUB, SHEET_MODEL_OWN };
enum { SHEET_MODEL_NOWHERE = 0, SHEET_MODEL_TOP, SHEET_MODEL_BOTTOM };
enum { SHEET_MODEL_PAGE = 255 };

typedef enum sheet_model_word {
    SHEET_MODEL_MOVE = 0,
    SHEET_MODEL_ADD,
    SHEET_MODEL_CLOSE,
    SHEET_MODEL_SET,
    SHEET_MODEL_SIZE,
    SHEET_MODEL_TITLE,
    SHEET_MODEL_FOLLOW,
    SHEET_MODEL_AGAIN
} sheet_model_word;

typedef struct sheet_model_list {
    uint8_t names[SHEET_MODEL_LIST];
    bool fresh[SHEET_MODEL_LIST];
    uint8_t count;
    uint8_t over;
} sheet_model_list;

typedef struct sheet_model_sheet {
    sheet_model_list order;
    bool has_order;
    bool has_later;
    bool closed[SHEET_MODEL_ITEMS];
    bool added[SHEET_MODEL_ITEMS];
    uint8_t values[2][SHEET_MODEL_ITEMS];
    uint8_t sizes[SHEET_MODEL_ITEMS];
    uint8_t title;
} sheet_model_sheet;

typedef struct sheet_model_world {
    sheet_model_list compiled;
    bool gone[SHEET_MODEL_ITEMS];
    sheet_model_sheet club;
    sheet_model_sheet own;
    uint8_t kind;
    bool is_owner;
    uint16_t most;
    size_t sheet_max;
} sheet_model_world;

typedef struct sheet_model_line {
    sheet_model_word word;
    uint8_t name;
    uint8_t side;
    uint8_t target;
    uint8_t key;
    uint8_t value;
} sheet_model_line;

void sheet_model_begin(void);
__attribute__((warn_unused_result)) const char *sheet_model_name(uint8_t item);
__attribute__((warn_unused_result)) const char *sheet_model_value(uint8_t key, uint8_t value);
__attribute__((warn_unused_result)) const char *sheet_model_width(uint8_t width);
__attribute__((warn_unused_result)) const char *sheet_model_title(uint8_t title);
__attribute__((warn_unused_result)) bool sheet_model_has(const sheet_model_list *list, uint8_t name);
void sheet_model_put(sheet_model_list *list, uint8_t place, uint8_t name);
void sheet_model_take(sheet_model_list *list, uint8_t name);
void sheet_model_lay(const sheet_model_world *world, sheet_model_list *base, sheet_model_list *page);
void sheet_model_write(const sheet_model_sheet *sheet, char *text);
__attribute__((warn_unused_result)) uint16_t sheet_model_apply(sheet_model_world *world, const sheet_model_line *line, const char *present, char *text);

#endif
