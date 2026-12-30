#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/ds/sharesplit/src/sharesplit_internal.h"

enum { MEDIAN_HALVES = 2 };

static uint64_t count_of(const sharesplit_book *book) {
    return book->entered < SHARESPLIT_RISES ? book->entered : SHARESPLIT_RISES;
}

static uint64_t rank_of(const sharesplit_book *book, uint64_t place) {
    uint64_t rank = 0;
    for (uint64_t index = 0; index < count_of(book); index++) {
        uint64_t other = book->rises_ppm[index] * book->prices[place];
        uint64_t own = book->rises_ppm[place] * book->prices[index];
        if (other < own || (other == own && index < place)) rank++;
    }
    return rank;
}

static uint64_t middle_of(const sharesplit_book *book) {
    uint64_t wanted = (count_of(book) - 1u) / MEDIAN_HALVES;
    uint64_t place = 0;
    while (rank_of(book, place) != wanted) place++;
    return place;
}

sharesplit_expected sharesplit_usual(const sharesplit_book *book, uint64_t list_price) {
    uint64_t middle = 0;
    if (count_of(book) < SHARESPLIT_ENOUGH) return (sharesplit_expected){0, false};
    middle = middle_of(book);
    return (sharesplit_expected){list_price * book->rises_ppm[middle] / book->prices[middle], true};
}

sharesplit_expected sharesplit_expect(const sharesplit_book *book, uint64_t list_price) {
    return list_price > SHARESPLIT_PRICE_MOST ? (sharesplit_expected){0, false} : sharesplit_usual(book, list_price);
}

void sharesplit_enter(sharesplit_book *book, uint64_t list_price, uint64_t rise_ppm) {
    uint64_t place = book->entered % SHARESPLIT_RISES;
    book->prices[place] = list_price;
    book->rises_ppm[place] = rise_ppm;
    book->entered++;
}
