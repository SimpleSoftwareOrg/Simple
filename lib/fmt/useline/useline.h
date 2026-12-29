#ifndef LIB_FMT_USELINE_USELINE_H
#define LIB_FMT_USELINE_USELINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    USELINE_FORM = 1,
    USELINE_LINE_MOST = 512,
    USELINE_NONE = -1,
    USELINE_NAME_MOST = 48,
    USELINE_FOLDER_MOST = 127,
    USELINE_SCREENS = 512,
    USELINE_ELEMENTS = 8192,
    USELINE_VERSION_MOST = 9999,
    USELINE_TENS_MOST = 2000,
    USELINE_ORDER_MOST = 1000000,
    USELINE_LENGTH_MOST_S = 86400,
    USELINE_TOUCHED_MOST = 255,
    USELINE_TAP_MOST_US = 600000000,
    USELINE_GHOSTS = 6,
    USELINE_RESULTS = 4
};

typedef enum {
    USELINE_BEGINS = 0,
    USELINE_ENDS,
    USELINE_SEEN,
    USELINE_USED,
    USELINE_GHOST,
    USELINE_FORM_LEFT,
    USELINE_TAP,
    USELINE_KINDS
} useline_kind;

typedef enum {
    USELINE_GOOD = 0,
    USELINE_E_LONG,
    USELINE_E_SIGN,
    USELINE_E_KIND,
    USELINE_E_VERSION,
    USELINE_E_FIELDS,
    USELINE_E_VALUE
} useline_fault;

typedef struct useline_line {
    useline_kind kind;
    uint64_t session;
    int64_t order;
    int64_t screen;
    int64_t element;
    int64_t what;
    int64_t touched;
    int64_t length_s;
    int64_t browser;
    int64_t browser_version;
    int64_t platform;
    int64_t width_tens;
    int64_t height_tens;
    int64_t brand;
    int64_t reacted_us;
    int64_t sent_us;
    int64_t answered_us;
    int64_t drawn_us;
} useline_line;

typedef enum {
    USELINE_LIST_GOOD = 0,
    USELINE_LIST_E_FORM,
    USELINE_LIST_E_TWO_NAMES,
    USELINE_LIST_E_ROOM
} useline_list_fault;

typedef struct useline_list_answer {
    useline_list_fault fault;
    uint32_t line;
} useline_list_answer;

typedef struct useline_screen {
    uint32_t number;
    uint32_t first;
    uint32_t count;
    char name[USELINE_NAME_MOST + 1];
    uint8_t reserved[3];
} useline_screen;

typedef struct useline_element {
    uint32_t number;
    char name[USELINE_NAME_MOST + 1];
    uint8_t reserved[3];
} useline_element;

typedef struct useline_list {
    uint32_t screen_count;
    uint32_t element_count;
    useline_screen screens[USELINE_SCREENS];
    useline_element elements[USELINE_ELEMENTS];
} useline_list;

typedef struct useline_names {
    core_str_t screen;
    core_str_t element;
    uint32_t others;
} useline_names;

__attribute__((warn_unused_result)) uint32_t useline_number(core_str_t name);
__attribute__((warn_unused_result)) useline_fault useline_read(core_str_t text, useline_line *line);
__attribute__((warn_unused_result)) bool useline_write(core_buf_t *into, const useline_line *line);
__attribute__((warn_unused_result)) const char *useline_brand(int64_t brand);

__attribute__((warn_unused_result)) useline_list_answer useline_list_read(useline_list *list, core_str_t text);
__attribute__((warn_unused_result)) useline_names useline_look(const useline_list *list, const useline_line *line);

#endif
