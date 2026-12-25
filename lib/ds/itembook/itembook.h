#ifndef LIB_DS_ITEMBOOK_ITEMBOOK_H
#define LIB_DS_ITEMBOOK_ITEMBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/slotindex/slotindex.h"

enum {
    ITEMBOOK_OPEN_MOST = 4096,
    ITEMBOOK_CHILDREN_MOST = 32,
    ITEMBOOK_LEVELS_MOST = 6,
    ITEMBOOK_BELOW_MOST = 64,
    ITEMBOOK_PAIRS_MOST = 8192,
    ITEMBOOK_ROWS_MOST = 32768,
    ITEMBOOK_ENDED_MOST = 16384,
    ITEMBOOK_ENDED_DAYS = 30,
    ITEMBOOK_TITLE_BYTES = 200,
    ITEMBOOK_HASH_BYTES = 32,
    ITEMBOOK_STAGES_MOST = 64,
    ITEMBOOK_WHY_DOUBLE = 3,
    ITEMBOOK_WHY_MOST = 16,
    ITEMBOOK_STAYS_MS = 604800000
};

typedef struct itembook_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} itembook_key;

typedef struct itembook_cause {
    uint64_t number;
    uint32_t project;
    uint8_t kind;
    uint8_t reserved[3];
} itembook_cause;

typedef struct itembook_version {
    uint64_t number;
    uint8_t kind;
} itembook_version;

typedef enum {
    ITEMBOOK_WISH = 1,
    ITEMBOOK_BUG,
    ITEMBOOK_PART,
    ITEMBOOK_REPAIR,
    ITEMBOOK_INVESTIGATION,
    ITEMBOOK_GOAL,
    ITEMBOOK_NOTE,
    ITEMBOOK_HELD_TEST,
    ITEMBOOK_INCIDENT,
    ITEMBOOK_FAILED_TEST
} itembook_kind;

typedef enum { ITEMBOOK_OWNER = 1, ITEMBOOK_USER, ITEMBOOK_FACTORY, ITEMBOOK_FOREIGN } itembook_origin;

typedef enum { ITEMBOOK_PRIVATE = 0, ITEMBOOK_PUBLIC } itembook_sight;

typedef enum {
    ITEMBOOK_OPEN = 0,
    ITEMBOOK_APPROVED,
    ITEMBOOK_DONE,
    ITEMBOOK_DROPPED,
    ITEMBOOK_DOUBLE,
    ITEMBOOK_REPLACED,
    ITEMBOOK_ALREADY_DONE
} itembook_how;

typedef struct itembook_item {
    itembook_key key;
    itembook_key parent;
    itembook_key points_back;
    uint64_t cause;
    uint64_t words_length;
    uint64_t part;
    uint64_t version;
    int64_t asked_us;
    uint64_t stages;
    uint32_t number;
    uint32_t project;
    itembook_kind kind;
    itembook_origin origin;
    itembook_sight sight;
    uint32_t table;
    uint32_t title_length;
    uint8_t cause_kind;
    uint8_t version_kind;
    uint8_t level_by;
    uint8_t reserved;
    uint8_t words_hash[ITEMBOOK_HASH_BYTES];
    char title[ITEMBOOK_TITLE_BYTES];
} itembook_item;

typedef struct itembook_move {
    itembook_key item;
    uint32_t table;
} itembook_move;

typedef struct itembook_stage {
    itembook_key item;
    uint32_t stage;
} itembook_stage;

typedef struct itembook_words {
    itembook_key item;
    uint64_t words_length;
    uint32_t title_length;
    uint8_t words_hash[ITEMBOOK_HASH_BYTES];
    char title[ITEMBOOK_TITLE_BYTES];
} itembook_words;

typedef struct itembook_need {
    itembook_key item;
    itembook_key other;
    uint32_t why;
    bool waits;
} itembook_need;

typedef struct itembook_close {
    itembook_key item;
    itembook_key other;
    itembook_version version;
    uint64_t time_ms;
    itembook_how how;
} itembook_close;

typedef struct itembook_row {
    itembook_item item;
    itembook_key other;
    uint64_t closed_ms;
    uint64_t tree_closed_ms;
    itembook_how how;
    uint32_t parent;
    uint32_t first_child;
    uint32_t next_sibling;
    uint32_t children;
    uint32_t open_children;
    uint32_t below;
    uint32_t walk;
} itembook_row;

typedef struct itembook_ended {
    itembook_cause cause;
    itembook_key item;
    uint64_t closed_ms;
    uint64_t version;
    itembook_how how;
    uint32_t older;
    uint32_t newer;
    uint8_t version_kind;
    uint8_t reserved[3];
} itembook_ended;

typedef struct itembook_pair {
    uint16_t waiter;
    uint16_t other;
    uint16_t reasons;
} itembook_pair;

typedef struct itembook_state {
    uint32_t open;
    uint32_t first_free;
    uint32_t pair_count;
    itembook_pair pairs[ITEMBOOK_PAIRS_MOST];
    slotindex index;
    uint32_t ended_count;
    uint32_t oldest;
    uint32_t newest;
    itembook_ended ended[ITEMBOOK_ENDED_MOST];
    slotindex ended_index;
} itembook_state;

_Static_assert(sizeof(itembook_key) == 16, "a key is 16 bytes");
_Static_assert(sizeof(itembook_cause) == 16, "a cause is 16 bytes without a gap");
_Static_assert(sizeof(itembook_item) == 360, "an item is 360 bytes without a gap");
_Static_assert(sizeof(itembook_row) == 424, "a row is 424 bytes without a gap");
_Static_assert(sizeof(itembook_ended) == 64, "an ended cause is 64 bytes without a gap");
_Static_assert(sizeof(itembook_pair) == 6, "a pair is 6 bytes without a gap");
_Static_assert(sizeof(itembook_state) == 2146328, "a state is 2,146,328 bytes without a gap");

typedef struct itembook {
    itembook_state *state;
    itembook_row *rows;
    uint32_t capacity;
} itembook;

typedef enum {
    ITEMBOOK_APPLIED = 0,
    ITEMBOOK_NO_KEY,
    ITEMBOOK_UNKNOWN_VALUE,
    ITEMBOOK_TITLE_TOO_LONG,
    ITEMBOOK_KEY_USED,
    ITEMBOOK_NO_SUCH_PARENT,
    ITEMBOOK_PARENT_CLOSED,
    ITEMBOOK_CAUSE_IS_OPEN,
    ITEMBOOK_TOO_DEEP,
    ITEMBOOK_CHILDREN_FULL,
    ITEMBOOK_TREE_FULL,
    ITEMBOOK_OPEN_FULL,
    ITEMBOOK_ROWS_FULL,
    ITEMBOOK_NO_SUCH_ITEM,
    ITEMBOOK_ITEM_CLOSED,
    ITEMBOOK_SAME_STAGE,
    ITEMBOOK_WAITS_ALREADY,
    ITEMBOOK_DOES_NOT_WAIT,
    ITEMBOOK_PAIRS_FULL,
    ITEMBOOK_RING,
    ITEMBOOK_CHILD_IS_OPEN,
    ITEMBOOK_STAGE_NOT_OPEN,
    ITEMBOOK_SAME_TABLE
} itembook_rc;

typedef struct itembook_answer {
    itembook_rc rc;
    itembook_key there;
} itembook_answer;

typedef struct itembook_known {
    itembook_key item;
    itembook_version version;
    itembook_how how;
} itembook_known;

itembook_answer itembook_opened(const itembook *book, const itembook_item *fact);
itembook_rc itembook_moved(const itembook *book, const itembook_move *fact);
itembook_rc itembook_stage_opened(const itembook *book, const itembook_stage *fact);
itembook_rc itembook_stage_closed(const itembook *book, const itembook_stage *fact);
itembook_rc itembook_reworded(const itembook *book, const itembook_words *fact);
itembook_rc itembook_needs(const itembook *book, const itembook_need *fact);
itembook_rc itembook_closed(const itembook *book, const itembook_close *fact);
uint32_t itembook_sweep(const itembook *book, uint64_t now_ms);
const itembook_row *itembook_find(const itembook *book, const itembook_key *key);
itembook_known itembook_knows(const itembook *book, const itembook_cause *cause, uint64_t now_ms);
bool itembook_closed_for(const itembook *book, const itembook_cause *cause, const itembook_version *version, uint64_t now_ms);
uint64_t itembook_stages(const itembook *book, const itembook_key *key);
bool itembook_waits(const itembook *book, const itembook_key *key);
uint32_t itembook_waits_for(const itembook *book, const itembook_key *item, const itembook_key *other);

#endif
