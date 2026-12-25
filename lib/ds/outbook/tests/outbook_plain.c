#include "lib/ds/outbook/tests/outbook_plain.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/outbook/tests/outbook_kit.h"

enum { KEEPS = 3, KEEP_STRIDE = 7, DAY_S = 86400 };

typedef enum group { GOING, FORGOTTEN, IN_MEMORY, ON_DISK, ANY } group;

typedef bool (*handler)(outbook_plain *plain, const outbook_step *step);

static const uint64_t largest = 1099511627776;

void outbook_plain_begin(outbook_plain *plain, uint32_t rows, uint64_t memory, uint64_t disk) {
    *plain = (outbook_plain){0};
    outbook_kit_begin(&plain->book, rows, memory, disk);
}

static uint64_t held_in(const outbook_plain *plain, outbook_place place) {
    uint64_t sum = 0;
    for (uint32_t number = 0; number < OUTBOOK_PLAIN_OUTPUTS; number++) {
        const outbook_plain_row *row = &plain->rows[number];
        if (row->there && row->place == place) sum += row->size;
    }
    return sum;
}

static uint32_t count_of(const outbook_plain *plain) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < OUTBOOK_PLAIN_OUTPUTS; number++) count += plain->rows[number].there ? 1 : 0;
    return count;
}

static bool is_in(const outbook_plain_row *row, group wanted, uint64_t now_s) {
    if (!row->there || row->pins != 0) return false;
    if (wanted == GOING) return row->going;
    if (wanted == FORGOTTEN) return row->workspace != 0 && row->used_s + DAY_S <= now_s;
    if (wanted == IN_MEMORY) return row->place == OUTBOOK_MEMORY;
    return wanted == ANY || row->place == OUTBOOK_DISK;
}

static const outbook_plain_row *oldest(const outbook_plain *plain, group wanted, uint64_t now_s) {
    const outbook_plain_row *best = NULL;
    for (uint32_t number = 0; number < OUTBOOK_PLAIN_OUTPUTS; number++) {
        const outbook_plain_row *row = &plain->rows[number];
        if (is_in(row, wanted, now_s) && (best == NULL || row->used_s < best->used_s)) best = row;
    }
    return best;
}

static outbook_order order_for(const outbook_plain *plain, outbook_kind kind, const outbook_plain_row *row) {
    uint32_t number = 0;
    if (row == NULL) return (outbook_order){0};
    while (&plain->rows[number] != row) number++;
    return (outbook_order){.kind = kind, .from = row->place, .digest = outbook_kit_digest(number), .size = row->size};
}

static outbook_order order_of_memory(const outbook_plain *plain, uint64_t now_s) {
    const outbook_plain_row *row = oldest(plain, IN_MEMORY, now_s);
    uint64_t limit = plain->book.limits[OUTBOOK_DISK];
    if (row->size > limit) return order_for(plain, OUTBOOK_DROP, row);
    if (held_in(plain, OUTBOOK_DISK) + row->size <= limit) return order_for(plain, OUTBOOK_MOVE, row);
    return order_for(plain, OUTBOOK_DROP, oldest(plain, ANY, now_s));
}

static outbook_order expected_order(const outbook_plain *plain, uint64_t now_s) {
    const outbook_plain_row *row = oldest(plain, GOING, now_s);
    if (row == NULL) row = oldest(plain, FORGOTTEN, now_s);
    if (row == NULL && held_in(plain, OUTBOOK_DISK) > plain->book.limits[OUTBOOK_DISK]) row = oldest(plain, ON_DISK, now_s);
    if (row != NULL) return order_for(plain, OUTBOOK_DROP, row);
    if (held_in(plain, OUTBOOK_MEMORY) > plain->book.limits[OUTBOOK_MEMORY] && oldest(plain, IN_MEMORY, now_s) != NULL) {
        return order_of_memory(plain, now_s);
    }
    return order_for(plain, OUTBOOK_DROP, count_of(plain) == plain->book.memory.row_count ? oldest(plain, ANY, now_s) : NULL);
}

static void use_plainly(outbook_plain_row *row, const outbook_step *step) {
    row->used_s = row->used_s > step->now_s ? row->used_s : step->now_s;
    row->workspace = row->workspace == step->workspace ? row->workspace : 0;
    row->going = false;
}

static outbook_rc put_plainly(outbook_plain *plain, const outbook_step *step) {
    outbook_plain_row *row = &plain->rows[step->number];
    if (row->there && row->size != step->size) return OUTBOOK_OTHER_SIZE;
    if (row->there) {
        use_plainly(row, step);
        return OUTBOOK_KNOWN;
    }
    if (step->size > largest) return OUTBOOK_TOO_LARGE;
    if (count_of(plain) == plain->book.memory.row_count) return OUTBOOK_FULL;
    *row = (outbook_plain_row){.size = step->size, .workspace = step->workspace, .used_s = step->now_s, .place = step->place, .there = true};
    return OUTBOOK_ADDED;
}

static bool do_put(outbook_plain *plain, const outbook_step *step) {
    outbook_output output = {outbook_kit_digest(step->number), step->size, step->workspace, step->now_s, step->place};
    outbook_rc expected = put_plainly(plain, step);
    if (expected == OUTBOOK_FULL) plain->fulls++;
    return outbook_put(&plain->book, &output) == expected;
}

static bool do_use(outbook_plain *plain, const outbook_step *step) {
    outbook_plain_row *row = &plain->rows[step->number];
    outbook_digest digest = outbook_kit_digest(step->number);
    if (row->there) use_plainly(row, step);
    return outbook_use(&plain->book, &digest, step->workspace, step->now_s) == row->there;
}

static bool do_pin(outbook_plain *plain, const outbook_step *step) {
    outbook_plain_row *row = &plain->rows[step->number];
    outbook_digest digest = outbook_kit_digest(step->number);
    if (row->there) row->pins++;
    return outbook_pin(&plain->book, &digest) == row->there;
}

static bool do_unpin(outbook_plain *plain, const outbook_step *step) {
    outbook_plain_row *row = &plain->rows[step->number];
    outbook_digest digest = outbook_kit_digest(step->number);
    bool pinned = row->pins != 0;
    if (pinned) row->pins--;
    return outbook_unpin(&plain->book, &digest) == pinned;
}

static bool do_done(outbook_plain *plain, const outbook_step *step) {
    outbook_digest keep[KEEPS];
    uint32_t marked = 0;
    for (uint32_t index = 0; index < KEEPS; index++) keep[index] = outbook_kit_digest(step->number + index * KEEP_STRIDE);
    for (uint32_t number = 0; number < OUTBOOK_PLAIN_OUTPUTS; number++) {
        outbook_plain_row *row = &plain->rows[number];
        bool kept = number == step->number || number == step->number + KEEP_STRIDE || number == step->number + 2 * KEEP_STRIDE;
        if (step->workspace == 0 || !row->there || row->workspace != step->workspace || kept || row->going) continue;
        row->going = true;
        marked++;
    }
    return outbook_done(&plain->book, step->workspace, keep, KEEPS) == marked;
}

static bool do_lose(outbook_plain *plain, const outbook_step *step) {
    outbook_digest digest = outbook_kit_digest(step->number);
    bool there = plain->rows[step->number].there;
    plain->rows[step->number] = (outbook_plain_row){0};
    return outbook_lose(&plain->book, &digest) == there;
}

static bool same_order(const outbook_order *left, const outbook_order *right) {
    return left->kind == right->kind && left->from == right->from && left->size == right->size &&
           memcmp(left->digest.bytes, right->digest.bytes, OUTBOOK_DIGEST_BYTES) == 0;
}

static bool do_next(outbook_plain *plain, const outbook_step *step) {
    outbook_order expected = expected_order(plain, step->now_s);
    outbook_order order;
    bool found = outbook_next(&plain->book, step->now_s, &order);
    return found == (expected.kind != OUTBOOK_NOTHING) && same_order(&order, &expected);
}

static bool do_carry(outbook_plain *plain, const outbook_step *step) {
    outbook_order order = expected_order(plain, step->now_s);
    outbook_plain_row *row = &plain->rows[outbook_kit_number(&order.digest)];
    if (!do_next(plain, step)) return false;
    if (order.kind == OUTBOOK_NOTHING) return !outbook_carried(&plain->book, &order);
    if (order.kind == OUTBOOK_MOVE) {
        row->place = OUTBOOK_DISK;
        plain->moves++;
    } else {
        *row = (outbook_plain_row){0};
        plain->drops++;
    }
    return outbook_carried(&plain->book, &order);
}

static bool same_row(const outbook_row *found, const outbook_plain_row *row) {
    if (found == NULL || !row->there) return found == NULL && !row->there;
    return found->size == row->size && found->workspace == row->workspace && found->used_s == row->used_s && found->pins == row->pins &&
           found->place == row->place && found->going == row->going && !found->kept;
}

static bool agrees(const outbook_plain *plain) {
    for (uint32_t number = 0; number < OUTBOOK_PLAIN_OUTPUTS; number++) {
        outbook_digest digest = outbook_kit_digest(number);
        if (!same_row(outbook_find(&plain->book, &digest), &plain->rows[number])) return false;
    }
    return plain->book.count == count_of(plain) && plain->book.held[OUTBOOK_MEMORY] == held_in(plain, OUTBOOK_MEMORY) &&
           plain->book.held[OUTBOOK_DISK] == held_in(plain, OUTBOOK_DISK);
}

bool outbook_plain_step(outbook_plain *plain, const outbook_step *step) {
    static const handler handlers[OUTBOOK_PLAIN_ACTIONS] = {
        [OUTBOOK_PLAIN_PUT] = do_put,     [OUTBOOK_PLAIN_USE] = do_use,   [OUTBOOK_PLAIN_PIN] = do_pin,   [OUTBOOK_PLAIN_UNPIN] = do_unpin,
        [OUTBOOK_PLAIN_DONE] = do_done,   [OUTBOOK_PLAIN_LOSE] = do_lose, [OUTBOOK_PLAIN_NEXT] = do_next, [OUTBOOK_PLAIN_CARRY] = do_carry,
    };
    return handlers[step->action](plain, step) && agrees(plain);
}
