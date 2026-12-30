#ifndef LIB_DS_SHARESPLIT_SHARESPLIT_H
#define LIB_DS_SHARESPLIT_SHARESPLIT_H

#include <stdbool.h>
#include <stdint.h>

enum { SHARESPLIT_RISES = 20, SHARESPLIT_ENOUGH = 5, SHARESPLIT_POINT_PPM = 10000, SHARESPLIT_USED_MOST_PPM = 4000000 };

static const uint64_t SHARESPLIT_PRICE_MOST = 1000000000000;

typedef struct sharesplit_book {
    uint64_t entered;
    uint64_t prices[SHARESPLIT_RISES];
    uint64_t rises_ppm[SHARESPLIT_RISES];
} sharesplit_book;

_Static_assert(sizeof(sharesplit_book) == 328, "a book is 328 bytes");

typedef struct sharesplit_run {
    uint64_t run;
    uint64_t list_price;
    bool price_known;
} sharesplit_run;

typedef struct sharesplit_question {
    const sharesplit_run *runs;
    uint32_t count;
    uint32_t before_ppm;
    uint32_t after_ppm;
} sharesplit_question;

typedef struct sharesplit_part {
    uint64_t run;
    uint64_t share_ppm;
    bool known;
} sharesplit_part;

typedef struct sharesplit_answer {
    uint64_t rise_ppm;
    uint64_t explained_ppm;
    uint64_t not_explained_ppm;
    uint32_t runs_without_price;
    bool moved;
} sharesplit_answer;

typedef struct sharesplit_expected {
    uint64_t share_ppm;
    bool known;
} sharesplit_expected;

__attribute__((warn_unused_result)) bool sharesplit_add(sharesplit_book *book, const sharesplit_question *question, sharesplit_part *parts,
                                                        sharesplit_answer *answer);
__attribute__((warn_unused_result)) sharesplit_expected sharesplit_expect(const sharesplit_book *book, uint64_t list_price);

#endif
