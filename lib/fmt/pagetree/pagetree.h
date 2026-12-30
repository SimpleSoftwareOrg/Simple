#ifndef LIB_FMT_PAGETREE_PAGETREE_H
#define LIB_FMT_PAGETREE_PAGETREE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    PAGETREE_FORMAT_VERSION = 2,
    PAGETREE_LINE_MAX = 65536,
    PAGETREE_TOTAL_MAX = 1048576,
    PAGETREE_ITEMS_MAX = 2000,
    PAGETREE_NAME_MAX = 256,
    PAGETREE_TEXT_MAX = 262144,
    PAGETREE_SCREEN_WIDTH = 1280,
    PAGETREE_SCREEN_HEIGHT = 800,
    PAGETREE_JSON_DEPTH = 2,
    PAGETREE_HOST_MAX = 253,
    PAGETREE_FRAME_HOSTS_MAX = 8,
    PAGETREE_LINK_PATH_MAX = 2000,
    PAGETREE_FOLD_PHRASE_COUNT = 17,
    PAGETREE_FOLD_PHRASE_CAP = 48
};

typedef enum pagetree_code {
    PAGETREE_OK = 0,
    PAGETREE_E_ARG = 1,
    PAGETREE_E_EMPTY = 2,
    PAGETREE_E_LINE_LIMIT = 3,
    PAGETREE_E_TOTAL_LIMIT = 4,
    PAGETREE_E_UNTERMINATED_LINE = 5,
    PAGETREE_E_BAD_LINE_CHAR = 6,
    PAGETREE_E_JSON_SYNTAX = 7,
    PAGETREE_E_JSON_UTF8 = 8,
    PAGETREE_E_JSON_DEPTH = 9,
    PAGETREE_E_JSON_NUMBER = 10,
    PAGETREE_E_NOT_OBJECT = 11,
    PAGETREE_E_UNKNOWN_MEMBER = 12,
    PAGETREE_E_DUP_MEMBER = 13,
    PAGETREE_E_MISSING_MEMBER = 14,
    PAGETREE_E_BAD_TYPE = 15,
    PAGETREE_E_BAD_VERSION = 16,
    PAGETREE_E_SECOND_PAGE = 17,
    PAGETREE_E_MISSING_HEADER = 18,
    PAGETREE_E_MISSING_END = 19,
    PAGETREE_E_AFTER_END = 20,
    PAGETREE_E_BAD_COUNT = 21,
    PAGETREE_E_ITEM_LIMIT = 22,
    PAGETREE_E_TEXT_LIMIT = 23,
    PAGETREE_E_BAD_ROLE = 24,
    PAGETREE_E_BAD_BOX = 25,
    PAGETREE_E_BAD_URL = 26,
    PAGETREE_E_BAD_CUT = 27,
    PAGETREE_E_CUT = 28,
    PAGETREE_E_BAD_LINK = 29,
    PAGETREE_E_BAD_AT = 30,
    PAGETREE_E_BAD_HIT = 31
} pagetree_code;

typedef enum pagetree_role {
    PAGETREE_ROLE_ENTRY = 0,
    PAGETREE_ROLE_PASSWORD = 1,
    PAGETREE_ROLE_BUTTON = 2,
    PAGETREE_ROLE_LINK = 3,
    PAGETREE_ROLE_CHECK = 4,
    PAGETREE_ROLE_RADIO = 5,
    PAGETREE_ROLE_COMBO = 6,
    PAGETREE_ROLE_OPTION = 7,
    PAGETREE_ROLE_HEADING = 8,
    PAGETREE_ROLE_TEXT = 9,
    PAGETREE_ROLE_IMAGE = 10,
    PAGETREE_ROLE_FRAME = 11,
    PAGETREE_ROLE_ALERT = 12,
    PAGETREE_ROLE_OTHER = 13,
    PAGETREE_ROLE_DIALOG = 14,
    PAGETREE_ROLE_COUNT = 15
} pagetree_role;

typedef enum pagetree_flag {
    PAGETREE_FLAG_FOCUSED = 1u << 0,
    PAGETREE_FLAG_EDITABLE = 1u << 1,
    PAGETREE_FLAG_ENABLED = 1u << 2,
    PAGETREE_FLAG_CHECKED = 1u << 3,
    PAGETREE_FLAG_SELECTED = 1u << 4
} pagetree_flag;

typedef enum pagetree_name_flag {
    PAGETREE_NAME_OVERLONG = 1u << 0,
    PAGETREE_NAME_HIDDEN = 1u << 1,
    PAGETREE_NAME_NON_ASCII = 1u << 2,
    PAGETREE_NAME_MIXED = 1u << 3
} pagetree_name_flag;

typedef enum pagetree_find_status {
    PAGETREE_FIND_NONE = 0,
    PAGETREE_FIND_FOUND = 1,
    PAGETREE_FIND_SEVERAL = 2,
    PAGETREE_FIND_OUTSIDE = 3,
    PAGETREE_FIND_UNUSABLE = 4,
    PAGETREE_FIND_DISABLED = 5,
    PAGETREE_FIND_PARTLY_VISIBLE = 6,
    PAGETREE_FIND_COVERED = 7
} pagetree_find_status;

typedef enum pagetree_outside {
    PAGETREE_OUTSIDE_NONE = 0,
    PAGETREE_OUTSIDE_ABOVE = 1,
    PAGETREE_OUTSIDE_BELOW = 2,
    PAGETREE_OUTSIDE_SIDE = 3
} pagetree_outside;

typedef enum pagetree_blocker_status {
    PAGETREE_BLOCKER_NONE = 0,
    PAGETREE_BLOCKER_SIGN_IN = 1,
    PAGETREE_BLOCKER_CHALLENGE = 2,
    PAGETREE_BLOCKER_FRAME_UNREAD = 3,
    PAGETREE_BLOCKER_UNUSABLE = 4,
    PAGETREE_BLOCK_DIALOG = 5
} pagetree_blocker_status;

typedef enum pagetree_text_status {
    PAGETREE_TEXT_EQUAL = 0,
    PAGETREE_TEXT_DIFF = 1,
    PAGETREE_TEXT_NO_FIELD = 2,
    PAGETREE_TEXT_UNUSABLE = 3
} pagetree_text_status;

typedef enum pagetree_link_status {
    PAGETREE_LINK_YES = 0,
    PAGETREE_LINK_NO_ADDRESS = 1,
    PAGETREE_LINK_OTHER_HOST = 2,
    PAGETREE_LINK_OTHER_PATH = 3
} pagetree_link_status;

typedef enum pagetree_reach_status {
    PAGETREE_REACH_NOT_KNOWN = 0,
    PAGETREE_REACH_YES = 1,
    PAGETREE_REACH_COVERED = 2
} pagetree_reach_status;

typedef struct pagetree_box {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
} pagetree_box;

typedef struct pagetree_host_list {
    size_t count;
    core_str_t hosts[PAGETREE_FRAME_HOSTS_MAX];
} pagetree_host_list;

typedef struct pagetree_item {
    pagetree_role role;
    pagetree_box box;
    uint32_t present_flags;
    uint32_t flags;
    uint32_t name_len;
    uint32_t name_flags;
    uint32_t text_offset;
    uint32_t text_len;
    uint32_t host_len;
    uint32_t to_offset;
    uint32_t to_len;
    bool has_text;
    bool has_host;
    bool has_to;
    bool hit;
    char name[PAGETREE_NAME_MAX];
    char host[PAGETREE_HOST_MAX];
} pagetree_item;

typedef struct pagetree_item_info {
    pagetree_role role;
    pagetree_box box;
    uint32_t present_flags;
    uint32_t flags;
    uint32_t name_len;
    uint32_t name_flags;
    uint32_t text_len;
    uint32_t host_len;
    uint32_t to_len;
    bool has_text;
    bool has_host;
    bool has_to;
} pagetree_item_info;

typedef struct pagetree_find_result {
    pagetree_find_status status;
    uint32_t item;
    uint32_t center_x;
    uint32_t center_y;
    pagetree_outside outside;
} pagetree_find_result;

typedef struct pagetree_blocker_result {
    pagetree_blocker_status status;
    uint32_t item;
} pagetree_blocker_result;

typedef struct pagetree_text_result {
    pagetree_text_status status;
    size_t first_diff;
} pagetree_text_result;

typedef struct pagetree_doc {
    pagetree_code status;
    bool finished;
    bool password_seen;
    bool challenge_seen;
    bool dialog_seen;
    bool has_at;
    uint32_t at_x;
    uint32_t at_y;
    uint32_t ask;
    uint32_t item_count;
    uint32_t url_len;
    uint32_t text_used;
    uint32_t password_item;
    uint32_t challenge_item;
    uint32_t dialog_item;
    char url[PAGETREE_LINE_MAX];
    char text_pool[PAGETREE_TEXT_MAX];
    pagetree_item items[PAGETREE_ITEMS_MAX];
} pagetree_doc;

typedef struct pagetree_phrase_set {
    uint32_t codes[PAGETREE_FOLD_PHRASE_COUNT][PAGETREE_FOLD_PHRASE_CAP];
    size_t lens[PAGETREE_FOLD_PHRASE_COUNT];
} pagetree_phrase_set;

typedef struct pagetree_reader {
    jpull_t pull;
    size_t total_bytes;
    uint32_t expected_items;
    bool started;
    bool header_seen;
    bool end_seen;
    pagetree_phrase_set phrases;
    unsigned char scratch[PAGETREE_LINE_MAX];
} pagetree_reader;

__attribute__((warn_unused_result)) pagetree_code pagetree_begin(pagetree_reader *reader, pagetree_doc *doc);
__attribute__((warn_unused_result)) pagetree_code pagetree_feed_line(pagetree_reader *reader, pagetree_doc *doc, core_str_t line);
__attribute__((warn_unused_result)) pagetree_code pagetree_finish(pagetree_reader *reader, pagetree_doc *doc);
__attribute__((warn_unused_result)) pagetree_code pagetree_parse(pagetree_reader *reader, pagetree_doc *doc, core_str_t input);

__attribute__((warn_unused_result)) bool pagetree_ask(const pagetree_doc *doc, uint32_t *ask_out);
__attribute__((warn_unused_result)) bool pagetree_item_count(const pagetree_doc *doc, uint32_t *count_out);
__attribute__((warn_unused_result)) bool pagetree_item_info_get(const pagetree_doc *doc, uint32_t index, pagetree_item_info *info_out);

__attribute__((warn_unused_result)) pagetree_find_result pagetree_find(const pagetree_doc *doc, pagetree_role role, core_str_t name);
__attribute__((warn_unused_result)) pagetree_blocker_result pagetree_blocker(const pagetree_doc *doc, const pagetree_host_list *allowed_hosts,
                                                                             const pagetree_box *target);
__attribute__((warn_unused_result)) pagetree_text_result pagetree_text_equal(const pagetree_doc *doc, uint32_t index, core_str_t approved);

__attribute__((warn_unused_result)) bool pagetree_is_start_page(const pagetree_doc *doc);
__attribute__((warn_unused_result)) bool pagetree_host_is(const pagetree_doc *doc, core_str_t host);
__attribute__((warn_unused_result)) bool pagetree_path_starts(const pagetree_doc *doc, core_str_t prefix);
__attribute__((warn_unused_result)) pagetree_link_status pagetree_link_leads(const pagetree_doc *doc, uint32_t index, const pagetree_host_list *hosts,
                                                                             core_str_t path);
__attribute__((warn_unused_result)) bool pagetree_link_is(const pagetree_doc *doc, uint32_t index, core_str_t host, core_str_t path);
__attribute__((warn_unused_result)) pagetree_reach_status pagetree_reaches(const pagetree_doc *doc, uint32_t index, uint32_t point_x, uint32_t point_y);
__attribute__((warn_unused_result)) bool pagetree_url_host_is(core_str_t url, core_str_t host);
__attribute__((warn_unused_result)) bool pagetree_url_path_starts(core_str_t url, core_str_t prefix);

#endif
