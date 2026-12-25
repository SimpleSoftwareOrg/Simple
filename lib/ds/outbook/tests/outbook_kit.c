#include "lib/ds/outbook/tests/outbook_kit.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { FILLER = 0xA5, ORDERS = 100, ORDER_LETTERS = 10, DIGITS = 5, TEN = 10 };

static outbook_row g_rows[OUTBOOK_KIT_ROWS];
static uint32_t g_queues[OUTBOOK_QUEUES][OUTBOOK_KIT_ROWS];
static char g_text[ORDERS * ORDER_LETTERS + 1];
static uint32_t g_length;

outbook_digest outbook_kit_digest(uint32_t number) {
    outbook_digest digest;
    memset(digest.bytes, FILLER, sizeof digest.bytes);
    digest.bytes[0] = number >> 8 & UINT8_MAX;
    digest.bytes[1] = number & UINT8_MAX;
    return digest;
}

uint32_t outbook_kit_number(const outbook_digest *digest) {
    return digest->bytes[0] * 256u + digest->bytes[1];
}

void outbook_kit_begin(outbook *book, uint32_t rows, uint64_t memory, uint64_t disk) {
    uint64_t limits[OUTBOOK_PLACES] = {memory, disk};
    outbook_memory table = {.rows = g_rows, .queues = {g_queues[0], g_queues[1], g_queues[2]}, .row_count = rows};
    memset(g_rows, FILLER, sizeof g_rows);
    memset(g_queues, FILLER, sizeof g_queues);
    outbook_init(book, &table, limits);
}

outbook_output outbook_kit_output(uint32_t number, outbook_place place, uint64_t workspace, uint64_t used_s) {
    return (outbook_output){outbook_kit_digest(number), OUTBOOK_KIT_BYTES, workspace, used_s, place};
}

outbook_rc outbook_kit_put(outbook *book, outbook_output output) {
    return outbook_put(book, &output);
}

static void add_letter(char letter) {
    g_text[g_length] = letter;
    g_length++;
    g_text[g_length] = '\0';
}

static void add_number(uint32_t number) {
    char digits[DIGITS];
    uint32_t count = 0;
    do {
        digits[count] = "0123456789"[number % TEN];
        count++;
        number /= TEN;
    } while (number != 0);
    for (; count != 0; count--) add_letter(digits[count - 1]);
}

static void add_order(const outbook_order *order) {
    if (g_length != 0) add_letter(' ');
    add_letter(order->kind == OUTBOOK_MOVE ? 'M' : 'D');
    add_number(outbook_kit_number(&order->digest));
    if (order->kind == OUTBOOK_DROP) add_letter(order->from == OUTBOOK_MEMORY ? 'm' : 'd');
}

const char *outbook_kit_settle(outbook *book, uint64_t now_s) {
    outbook_order order;
    g_length = 0;
    g_text[0] = '\0';
    for (uint32_t count = 0; count < ORDERS && outbook_next(book, now_s, &order); count++) {
        add_order(&order);
        if (!outbook_carried(book, &order)) add_letter('?');
    }
    return g_text;
}
