#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_card/tests/view_card_bench.h"

enum { SALES = 320, PAYEES = 128, WALLETS = 8, BUDGET = 24000, RESERVE = 128, FILLER = 43, PAD_MAX = 6, DIGITS_MAX = 6 };

static size_t count_of(const char *text, const char *needle) {
    size_t count = 0;
    for (const char *cursor = strstr(text, needle); cursor != NULL; cursor = strstr(cursor + 1, needle)) count++;
    return count;
}

static size_t line_length_of(const char *text, const char *needle) {
    const char *found = strstr(text, needle);
    const char *end;
    if (found == NULL) return 0;
    while (found > text && found[-1] != '\n') found--;
    end = strchr(found, '\n');
    return end == NULL ? strlen(found) : (size_t)(end - found) + 1u;
}

static size_t room_without(const char *text, size_t length, const char *needle) {
    return (size_t)BUDGET - RESERVE - (length - line_length_of(text, needle));
}

static uint32_t terminal_with(uint32_t extra_digits) {
    uint32_t terminal = CARD_TERMINAL;
    for (uint32_t digit = 0; digit < extra_digits; digit++) terminal *= 10u;
    return terminal;
}

static bool seed_sales(const uint32_t *extra) {
    if (!card_open()) return false;
    for (uint32_t slot = 0; slot < SALES; slot++) {
        bank_cardpay_sale sale = card_sale_of(10u + slot, card_local("2026-11-20", 13, 0) + slot * 60, 1000);
        sale.terminal = terminal_with(extra[slot]);
        if (!card_put_sale(&sale)) return false;
    }
    return true;
}

static void t_a_page_filled_to_the_last_byte_lists_its_last_payment(ctest_t *test) {
    static uint32_t extra[SALES];
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    const char *text;
    size_t listed;
    size_t room;
    CHECK(test, seed_sales(extra));
    text = card_text(&answered, &is_error);
    listed = count_of(text, " terminal 7001 payment ");
    room = room_without(text, card_text_length(), " more not shown; call again");
    CHECK(test, listed > 20 && listed < SALES && room < 400);
    for (size_t slot = 0; slot < listed && room > 0; slot++) {
        extra[slot] = room < DIGITS_MAX ? (uint32_t)room : DIGITS_MAX;
        room -= extra[slot];
    }
    CHECK_EQ_U64(test, room, 0);
    CHECK(test, seed_sales(extra));
    text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, room_without(text, card_text_length(), " more not shown; call again"), 0);
    CHECK_EQ_U64(test, count_of(text, " EUR terminal "), listed);
}

static void name_payee(uint32_t slot, uint32_t friendly_pad, uint32_t name_pad) {
    char account[40];
    char friendly[64];
    char name[64];
    snprintf(account, sizeof account, "%08x-0000-4000-8000-000000000000", slot + 1u);
    snprintf(friendly, sizeof friendly, "%03u%.*s", slot, (int)(FILLER + friendly_pad), "fffffffffffffffffffffffffffffffffffffffffffffffffff");
    snprintf(name, sizeof name, "%03u%.*s", slot, (int)(FILLER + name_pad), "nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn");
    (void)card_payee(account, card_ice_iban, friendly, name);
}

static bool seed_payees(const uint32_t *friendly_pad, const uint32_t *name_pad) {
    if (!card_open()) return false;
    for (uint32_t slot = 0; slot < WALLETS; slot++) {
        if (!card_balance(100000000001u + slot, 1000, VIEW_CARD_CURRENCY_EUR, 0)) return false;
    }
    for (uint32_t slot = 0; slot < PAYEES; slot++) name_payee(slot, friendly_pad[slot], name_pad[slot]);
    return card_wallet()->n_payees == PAYEES;
}

static size_t hidden_count(const char *text) {
    const char *found = strstr(text, " more saved beneficiaries not shown.");
    unsigned count = 0;
    while (found != NULL && found > text && found[-1] != '\n') found--;
    if (found == NULL || sscanf(found, "%u more", &count) != 1) return 0;
    return count;
}

static void t_a_beneficiary_ending_on_the_last_byte_is_listed(ctest_t *test) {
    static uint32_t friendly_pad[PAYEES];
    static uint32_t name_pad[PAYEES];
    bank_answered_card answered = card_wallet_query(false, NULL, NULL);
    bool is_error = true;
    const char *text;
    size_t hidden;
    size_t room;
    CHECK(test, seed_payees(friendly_pad, name_pad));
    text = card_text(&answered, &is_error);
    hidden = hidden_count(text);
    room = room_without(text, card_text_length(), " more saved beneficiaries not shown.");
    CHECK(test, hidden > 0 && hidden < PAYEES && room < 400);
    for (uint32_t slot = 0; slot < PAYEES && room > 0; slot++) {
        uint32_t take = room < PAD_MAX ? (uint32_t)room : PAD_MAX;
        friendly_pad[slot] = take;
        room -= take;
    }
    CHECK_EQ_U64(test, room, 0);
    CHECK(test, seed_payees(friendly_pad, name_pad));
    text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, hidden_count(text), hidden);
    CHECK_EQ_U64(test, room_without(text, card_text_length(), " more saved beneficiaries not shown."), 0);
}

static bool seed_receipts(const uint32_t *extra) {
    if (!card_open()) return false;
    for (uint32_t slot = 0; slot < 60u; slot++) {
        if (!card_sale(10u + slot, card_local("2026-11-20", 13, 0) + slot * 60, 101 + (int32_t)slot)) return false;
    }
    for (uint32_t slot = 0; slot < 600u; slot++) {
        uint32_t number = 10u + slot;
        for (uint32_t digit = 0; digit < extra[slot]; digit++) number *= 10u;
        if (!card_receipt(number, card_local("2026-11-20", 13, 0) + slot * 60, 50000 + (int32_t)slot, 0)) return false;
    }
    return true;
}

static size_t receipts_room(const char *text, size_t length) {
    size_t cut_line = line_length_of(text, " without a Viva payment not shown.");
    size_t more_line = line_length_of(text, " more not shown; call again");
    return (size_t)BUDGET - RESERVE - (length - cut_line - more_line);
}

static void t_a_receipt_ending_on_the_last_byte_is_listed(ctest_t *test) {
    static uint32_t extra[600];
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    const char *text;
    size_t listed;
    size_t room;
    CHECK(test, seed_receipts(extra));
    text = card_text(&answered, &is_error);
    listed = count_of(text, " EUR receipt ");
    room = receipts_room(text, card_text_length());
    CHECK(test, listed > 10 && listed < 600 && room < 400);
    for (size_t slot = 0; slot < listed && room > 0; slot++) {
        extra[slot] = room < DIGITS_MAX - 1u ? (uint32_t)room : DIGITS_MAX - 1u;
        room -= extra[slot];
    }
    CHECK_EQ_U64(test, room, 0);
    CHECK(test, seed_receipts(extra));
    text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, count_of(text, " EUR receipt "), listed);
    CHECK_EQ_U64(test, receipts_room(text, card_text_length()), 0);
}

static bool seed_amounts(const uint32_t *extra, const int32_t *amounts, uint32_t count) {
    if (!card_open()) return false;
    for (uint32_t slot = 0; slot < count; slot++) {
        bank_cardpay_sale sale = card_sale_of(10u + slot, card_local("2026-11-20", 13, 0) + slot * 60, amounts[slot]);
        sale.terminal = terminal_with(extra[slot]);
        if (!card_put_sale(&sale)) return false;
    }
    return true;
}

static size_t pad_payments(uint32_t *extra, size_t listed, size_t room) {
    for (size_t slot = 0; slot < listed && room > 0; slot++) {
        uint32_t take = room < DIGITS_MAX ? (uint32_t)room : DIGITS_MAX;
        extra[slot] = take;
        room -= take;
    }
    return room;
}

static bool bump_one_digit(uint32_t *extra, size_t listed) {
    for (size_t slot = 0; slot < listed; slot++) {
        if (extra[slot] >= DIGITS_MAX) continue;
        extra[slot]++;
        return true;
    }
    return false;
}

static void t_last_payment_adding_a_new_group_fits_or_undoes_at_the_byte(ctest_t *test) {
    static uint32_t extra[SALES];
    static int32_t amounts[SALES];
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    memset(extra, 0, sizeof extra);
    for (uint32_t slot = 0; slot < SALES; slot++) amounts[slot] = 1000 + (int32_t)slot;
    CHECK(test, seed_amounts(extra, amounts, SALES));
    const char *text = card_text(&answered, &is_error);
    size_t listed = count_of(text, " EUR terminal ");
    size_t room = room_without(text, card_text_length(), " more not shown; call again");
    CHECK(test, listed > 20 && pad_payments(extra, listed, room) == 0);
    CHECK(test, seed_amounts(extra, amounts, SALES));
    text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, room_without(text, card_text_length(), " more not shown; call again"), 0);
    CHECK_EQ_U64(test, count_of(text, " EUR terminal "), listed);
    CHECK(test, bump_one_digit(extra, listed) && seed_amounts(extra, amounts, SALES));
    CHECK_EQ_U64(test, count_of(card_text(&answered, &is_error), " EUR terminal "), listed - 1u);
}

static size_t prepare_group_boundary(uint32_t *extra, int32_t *amounts, uint32_t group_len) {
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    memset(extra, 0, SALES * sizeof extra[0]);
    for (uint32_t slot = 0; slot < SALES; slot++) amounts[slot] = slot < group_len - 1u ? 500 : 1000 + (int32_t)slot;
    if (!seed_amounts(extra, amounts, SALES)) return 0;
    size_t listed = count_of(card_text(&answered, &is_error), " EUR terminal ");
    if (listed <= group_len) return 0;
    amounts[listed - 1u] = 500;
    if (!seed_amounts(extra, amounts, (uint32_t)listed + 1u)) return 0;
    const char *text = card_text(&answered, &is_error);
    size_t room = room_without(text, card_text_length(), " more not shown; call again");
    return pad_payments(extra, listed, room) == 0 ? listed : 0;
}

static void t_last_payment_crossing_eight_to_nine_fits_or_undoes(ctest_t *test) {
    static uint32_t extra[SALES];
    static int32_t amounts[SALES];
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    size_t listed = prepare_group_boundary(extra, amounts, 9);
    CHECK(test, listed > 9 && seed_amounts(extra, amounts, (uint32_t)listed + 1u));
    const char *text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, room_without(text, card_text_length(), " more not shown; call again"), 0);
    CHECK(test, strstr(text, "- 9 payments of 5.00 EUR,") != NULL && strstr(text, ", ...\n") != NULL);
    CHECK(test, bump_one_digit(extra, listed) && seed_amounts(extra, amounts, (uint32_t)listed + 1u));
    text = card_text(&answered, &is_error);
    CHECK(test, strstr(text, "- 8 payments of 5.00 EUR,") != NULL && strstr(text, ", ...\n") == NULL);
}

static void t_last_payment_crossing_nine_to_ten_fits_or_undoes(ctest_t *test) {
    static uint32_t extra[SALES];
    static int32_t amounts[SALES];
    bank_answered_card answered = card_night("2026-11-20");
    bool is_error = true;
    size_t listed = prepare_group_boundary(extra, amounts, 10);
    CHECK(test, listed > 10 && seed_amounts(extra, amounts, (uint32_t)listed + 1u));
    const char *text = card_text(&answered, &is_error);
    CHECK_EQ_U64(test, room_without(text, card_text_length(), " more not shown; call again"), 0);
    CHECK(test, strstr(text, "- 10 payments of 5.00 EUR,") != NULL);
    CHECK(test, bump_one_digit(extra, listed) && seed_amounts(extra, amounts, (uint32_t)listed + 1u));
    CHECK(test, strstr(card_text(&answered, &is_error), "- 9 payments of 5.00 EUR,") != NULL);
}

CTEST_SUITE("view_card_exact",
            {"a_page_filled_to_the_last_byte_lists_its_last_payment", t_a_page_filled_to_the_last_byte_lists_its_last_payment},
            {"a_receipt_ending_on_the_last_byte_is_listed", t_a_receipt_ending_on_the_last_byte_is_listed},
            {"a_beneficiary_ending_on_the_last_byte_is_listed", t_a_beneficiary_ending_on_the_last_byte_is_listed},
            {"last_payment_adding_a_new_group_fits_or_undoes_at_the_byte", t_last_payment_adding_a_new_group_fits_or_undoes_at_the_byte},
            {"last_payment_crossing_eight_to_nine_fits_or_undoes", t_last_payment_crossing_eight_to_nine_fits_or_undoes},
            {"last_payment_crossing_nine_to_ten_fits_or_undoes", t_last_payment_crossing_nine_to_ten_fits_or_undoes})
