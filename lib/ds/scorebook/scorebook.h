#ifndef LIB_DS_SCOREBOOK_SCOREBOOK_H
#define LIB_DS_SCOREBOOK_SCOREBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    SCOREBOOK_PIECES = 64,
    SCOREBOOK_CELLS_MOST = 512,
    SCOREBOOK_ENOUGH = 30,
    SCOREBOOK_PRICES_ENOUGH = 10,
    SCOREBOOK_FINDINGS_MOST = 1000,
    SCOREBOOK_OF_MOST = 2 * SCOREBOOK_PIECES * SCOREBOOK_FINDINGS_MOST,
    SCOREBOOK_WHOLE_PPM = 1000000
};

static const uint64_t SCOREBOOK_TRIAL_US = 1209600000000;

enum {
    SCOREBOOK_MARK_CHECKED = 1,
    SCOREBOOK_MARK_GREEN = 2,
    SCOREBOOK_MARK_SENT_BACK = 4,
    SCOREBOOK_MARK_LANDED = 8,
    SCOREBOOK_MARK_TAKEN_BACK = 16,
    SCOREBOOK_MARK_GIVEN_UP = 32,
    SCOREBOOK_MARK_READ = 64
};

typedef struct scorebook_key {
    uint32_t job;
    uint32_t work_class;
    uint32_t model;
} scorebook_key;

typedef struct scorebook_piece {
    uint64_t item;
    uint64_t price;
    int64_t ended_us;
    int64_t taken_back_us;
    uint32_t share_ppm;
    uint32_t tries;
    uint32_t findings;
    uint32_t right;
    uint32_t missed;
    uint32_t marks;
} scorebook_piece;

typedef struct scorebook_cell {
    scorebook_key key;
    uint32_t count;
    uint32_t next;
    uint32_t reserved;
    scorebook_piece pieces[SCOREBOOK_PIECES];
} scorebook_cell;

_Static_assert(sizeof(scorebook_piece) == 56, "a piece is 56 bytes without a gap");
_Static_assert(sizeof(scorebook_cell) == 3608, "a cell is 3,608 bytes without a gap");
_Static_assert(SCOREBOOK_CELLS_MOST * sizeof(scorebook_cell) == 1847296, "the largest table is 1,847,296 bytes");

typedef enum {
    SCOREBOOK_TRIED = 1,
    SCOREBOOK_CHECK_GREEN,
    SCOREBOOK_CHECK_RED,
    SCOREBOOK_SENT_BACK,
    SCOREBOOK_LANDED,
    SCOREBOOK_TAKEN_BACK,
    SCOREBOOK_GIVEN_UP,
    SCOREBOOK_READ
} scorebook_happened;

typedef struct scorebook_fact {
    scorebook_key key;
    scorebook_happened what;
    uint64_t item;
    int64_t at_us;
    uint64_t price;
    uint32_t share_ppm;
    uint32_t findings;
    uint32_t right;
    uint32_t missed;
} scorebook_fact;

typedef enum {
    SCOREBOOK_NOTED = 0,
    SCOREBOOK_NOTHING_NEW,
    SCOREBOOK_BAD_FACT,
    SCOREBOOK_NO_ROOM,
    SCOREBOOK_NO_SUCH_PIECE,
    SCOREBOOK_NOT_LANDED
} scorebook_rc;

typedef enum { SCOREBOOK_IS_OPEN = 1, SCOREBOOK_IS_ACCEPTED, SCOREBOOK_IS_NOT_ACCEPTED } scorebook_end;

typedef enum {
    SCOREBOOK_GREEN_AT_ONCE = 1,
    SCOREBOOK_NEVER_SENT_BACK,
    SCOREBOOK_ACCEPTED,
    SCOREBOOK_RIGHT_FINDINGS,
    SCOREBOOK_FAULTS_NAMED
} scorebook_measure;

typedef struct scorebook_range {
    uint32_t low_ppm;
    uint32_t high_ppm;
} scorebook_range;

typedef struct scorebook_share {
    uint32_t pieces;
    uint32_t hits;
    uint32_t of;
    uint32_t share_ppm;
    scorebook_range range;
    bool enough;
} scorebook_share;

typedef struct scorebook_sums {
    uint64_t price;
    uint64_t share_ppm;
    uint64_t tries;
    uint32_t pieces;
    uint32_t open;
    uint32_t accepted;
} scorebook_sums;

typedef enum {
    SCOREBOOK_TOO_FEW = 0,
    SCOREBOOK_NO_DIFFERENCE_SEEN,
    SCOREBOOK_BETTER,
    SCOREBOOK_WORSE
} scorebook_difference;

typedef enum { SCOREBOOK_FROM_NOTHING = 0, SCOREBOOK_FROM_CELL, SCOREBOOK_FROM_JOB } scorebook_from;

typedef struct scorebook_price {
    uint64_t price;
    scorebook_from from;
} scorebook_price;

__attribute__((warn_unused_result)) scorebook_rc scorebook_note(scorebook_cell *cells, uint32_t capacity, const scorebook_fact *fact);
__attribute__((warn_unused_result)) const scorebook_cell *scorebook_find(const scorebook_cell *cells, uint32_t capacity, const scorebook_key *key);
__attribute__((warn_unused_result)) scorebook_end scorebook_end_of(const scorebook_piece *piece, int64_t now_us);
__attribute__((warn_unused_result)) scorebook_range scorebook_range_of(uint32_t hits, uint32_t of);
__attribute__((warn_unused_result)) scorebook_share scorebook_look(const scorebook_cell *cell, scorebook_measure measure, int64_t now_us);
__attribute__((warn_unused_result)) scorebook_sums scorebook_sum(const scorebook_cell *cell, int64_t now_us);
__attribute__((warn_unused_result)) scorebook_difference scorebook_compare(const scorebook_cell *left, const scorebook_cell *right, scorebook_measure measure,
                                                                           int64_t now_us);
__attribute__((warn_unused_result)) scorebook_price scorebook_expect(const scorebook_cell *cells, uint32_t capacity, const scorebook_key *key);

#endif
