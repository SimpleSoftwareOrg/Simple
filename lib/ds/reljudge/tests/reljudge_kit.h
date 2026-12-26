#ifndef LIB_DS_RELJUDGE_TESTS_RELJUDGE_KIT_H
#define LIB_DS_RELJUDGE_TESTS_RELJUDGE_KIT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"

enum { KIT_ORDER = 1, KIT_FEE, KIT_WAIVED, KIT_POINTS, KIT_LETTER, KIT_PIECES, KIT_QUOTE, KIT_UNKNOWN };
enum { KIT_FEE_NUMBER = 0, KIT_FEE_FEE, KIT_FEE_PRICE, KIT_FEE_COUNTRY, KIT_FEE_CODE, KIT_FEE_PADDING, KIT_FEE_FIELDS };
enum { KIT_ORDER_PRICE = 1, KIT_ORDER_COUNTRY = 2 };
enum { KIT_LETTER_CUSTOMER = 0, KIT_LETTER_TITLE, KIT_LETTER_BODY, KIT_LETTER_TEXT };
enum { KIT_PIECES_COUNT = 0, KIT_PIECES_PADDING, KIT_PIECE_NUMBER, KIT_PIECE_SORT, KIT_PIECE_SPARE, KIT_PIECE_AMOUNT };
enum { KIT_FRANCE = 250, KIT_BRITAIN = 826, KIT_CODE = 4, KIT_PIECES_MOST = 4, KIT_TEXT_MOST = 16 };

typedef struct reljudge_kit_order {
    uint64_t number;
    int64_t price;
    uint16_t country;
    uint8_t padding[6];
} reljudge_kit_order;

typedef struct reljudge_kit_fee {
    uint64_t number;
    int64_t fee;
    int64_t price;
    uint16_t country;
    char code[KIT_CODE];
    uint8_t padding[2];
} reljudge_kit_fee;

typedef struct reljudge_kit_letter {
    uint32_t customer;
    uint16_t title_bytes;
    uint16_t body_bytes;
    char text[KIT_TEXT_MOST];
} reljudge_kit_letter;

typedef struct reljudge_kit_piece {
    uint32_t number;
    uint8_t sort;
    uint8_t spare;
    int16_t amount;
} reljudge_kit_piece;

typedef struct reljudge_kit_pieces {
    uint32_t count;
    uint32_t padding;
    reljudge_kit_piece pieces[KIT_PIECES_MOST];
} reljudge_kit_pieces;

reljudge_kit_fee reljudge_kit_fee_of(uint16_t country, int64_t price, int64_t fee);
reljudge_record reljudge_kit_of_fee(const reljudge_kit_fee *fee);
reljudge_record reljudge_kit_of_order(const reljudge_kit_order *order);
reljudge_record reljudge_kit_of_letter(const reljudge_kit_letter *letter);
reljudge_record reljudge_kit_of_pieces(const reljudge_kit_pieces *pieces);
reljudge_record reljudge_kit_bare(uint16_t kind);

reljudge_row reljudge_kit_change(uint16_t kind, uint32_t field);
reljudge_row reljudge_kit_french_fee(void);

reljudge_book reljudge_kit_book(const reljudge_row *rows, uint32_t count);
reljudge_answer reljudge_kit_judge(const reljudge_row *row, reljudge_record before, reljudge_record after);
reljudge_answer reljudge_kit_fees(const reljudge_row *row, const reljudge_kit_fee *before, const reljudge_kit_fee *after);
void reljudge_kit_same(ctest_t *test, const reljudge_answer *answer);
void reljudge_kit_is(ctest_t *test, const reljudge_answer *answer, reljudge_verdict verdict, const reljudge_difference *first);

#endif
