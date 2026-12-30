#include "systems/notices/foryou/from_accounts/src/from_accounts_internal.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/units.h"

enum { DECIMAL_ROOM = 24 };

static void put_bytes(from_accounts_writer *writer, const void *data, size_t len) {
    if (writer->failed || len == 0) return;
    size_t left = writer->room - writer->used;
    if (data == NULL || len > left) {
        writer->failed = true;
        return;
    }
    const unsigned char *src = (const unsigned char *)data;
    for (size_t pos = 0; pos < len; pos++) {
        writer->bytes[writer->used] = src[pos];
        writer->used++;
    }
}

static void put_text(from_accounts_writer *writer, const char *text) {
    put_bytes(writer, text, strlen(text));
}

static void put_u64(from_accounts_writer *writer, uint64_t value) {
    static const char digit_chars[] = "0123456789";
    char reversed[DECIMAL_ROOM];
    char digits[DECIMAL_ROOM];
    size_t count = 0;
    if (value == 0) {
        put_bytes(writer, "0", 1);
        return;
    }
    while (value > 0 && count < DECIMAL_ROOM) {
        reversed[count] = digit_chars[value % CORE_DECIMAL_BASE];
        count++;
        value /= CORE_DECIMAL_BASE;
    }
    for (size_t index = 0; index < count; index++) {
        digits[index] = reversed[count - 1u - index];
    }
    put_bytes(writer, digits, count);
}

void from_accounts_write_title(from_accounts_writer *writer, const from_accounts_fact *fact) {
    put_text(writer, "Account ");
    put_u64(writer, fact->account);
}

static void put_window(from_accounts_writer *writer, uint32_t window) {
    if (window == FROM_ACCOUNTS_WINDOW_NONE) return;
    if (window == FROM_ACCOUNTS_WINDOW_FIVE_HOURS) {
        put_text(writer, " (five hours)");
        return;
    }
    if (window == FROM_ACCOUNTS_WINDOW_WEEK) {
        put_text(writer, " (week)");
        return;
    }
    put_text(writer, " (window ");
    put_u64(writer, window);
    put_text(writer, ")");
}

static void put_group(from_accounts_writer *writer, uint32_t group) {
    if (group == 0) return;
    put_text(writer, " Group ");
    put_u64(writer, group);
    put_text(writer, ".");
}

static void put_holds_up(from_accounts_writer *writer, const from_accounts_fact *fact) {
    if (!fact->holds_up_known) {
        put_text(writer, " How many pieces of work wait is not known.");
        return;
    }
    if (fact->holds_up == 0) {
        put_text(writer, " No work waits.");
        return;
    }
    if (fact->holds_up == 1) {
        put_text(writer, " 1 piece of work waits.");
        return;
    }
    put_text(writer, " ");
    put_u64(writer, fact->holds_up);
    put_text(writer, " pieces of work wait.");
}

static void put_forecast_and_goal(from_accounts_writer *writer, const from_accounts_fact *fact) {
    if (fact->forecast_known) {
        put_text(writer, " Forecast at reset: ");
        put_u64(writer, fact->forecast_permille);
        put_text(writer, " per mille.");
    } else {
        put_text(writer, " Forecast at reset is not known.");
    }
    if (fact->goal_known) {
        put_text(writer, " Goal: ");
        put_u64(writer, fact->goal_permille);
        put_text(writer, " per mille.");
    } else {
        put_text(writer, " Goal is not known.");
    }
}

static void put_pace_words(from_accounts_writer *writer, const from_accounts_fact *fact, uint16_t kind, bool until_known) {
    bool fast = kind == NOTICE_KIND_LIMIT_USED_TOO_FAST;
    put_text(writer, "Account ");
    put_u64(writer, fact->account);
    put_text(writer, fast ? " is used too fast." : " is used too slowly.");
    put_group(writer, fact->group);
    put_forecast_and_goal(writer, fact);
    if (fast) {
        put_text(writer, until_known ? " Slow down is proposed at the end time shown." : " Wait end is not known; no proposal runs.");
    } else {
        put_text(writer, until_known ? " Wait end is in the field." : " Wait end is not known.");
    }
    put_holds_up(writer, fact);
}

static void put_return(from_accounts_writer *writer, const from_accounts_fact *fact, bool until_known) {
    if (!until_known) {
        put_text(writer, " When it comes back is not known.");
        return;
    }
    bool passed = fact->now_s != 0 && fact->now_s >= fact->until_s;
    put_text(writer, passed ? " The end time shown has passed." : " Comes back at the end time shown.");
}

static void put_used_up_words(from_accounts_writer *writer, const from_accounts_fact *fact, bool until_known) {
    put_text(writer, "Account ");
    put_u64(writer, fact->account);
    put_text(writer, " is used up");
    put_window(writer, fact->window);
    put_text(writer, ".");
    put_group(writer, fact->group);
    put_return(writer, fact, until_known);
    put_text(writer, " Closed only when the account answers again.");
    put_holds_up(writer, fact);
}

static void put_empty_fit(from_accounts_writer *writer, const emptyrule_answer *empty) {
    if (empty->needed_ppm == UINT64_MAX) {
        put_text(writer, " Fits ");
        put_u64(writer, empty->fits_ppm);
        put_text(writer, " ppm; needed sum overflows.");
    } else {
        put_text(writer, " Fits ");
        put_u64(writer, empty->fits_ppm);
        put_text(writer, " of ");
        put_u64(writer, empty->needed_ppm);
        put_text(writer, " ppm.");
    }
    if (empty->guessed > 0) {
        put_text(writer, " ");
        put_u64(writer, empty->guessed);
        put_text(writer, empty->guessed == 1 ? " piece guessed." : " pieces guessed.");
    }
}

static void put_empty_early_words(from_accounts_writer *writer, const from_accounts_fact *fact, bool until_known) {
    bool will = fact->empty.verdict == EMPTYRULE_WILL_BE_EMPTY;
    put_text(writer, "Account ");
    put_u64(writer, fact->account);
    put_text(writer, will ? " will be empty before the work is done" : " may be empty before the work is done");
    put_window(writer, fact->window);
    put_text(writer, ".");
    put_group(writer, fact->group);
    put_empty_fit(writer, &fact->empty);
    put_text(writer, until_known ? " Reset is at the end time shown." : " Reset time is not known.");
    put_holds_up(writer, fact);
}

static void put_reset_unused_words(from_accounts_writer *writer, const from_accounts_fact *fact, bool until_known) {
    put_text(writer, "Granted reset of account ");
    put_u64(writer, fact->account);
    put_text(writer, " ends unused");
    put_window(writer, fact->window);
    put_text(writer, ".");
    put_group(writer, fact->group);
    put_text(writer, until_known ? " Ends at the end time shown." : " When it ends is not known.");
    put_holds_up(writer, fact);
}

static void put_money_limit_words(from_accounts_writer *writer, const from_accounts_fact *fact) {
    if (fact->group != 0) {
        put_text(writer, "Money limit ");
        put_u64(writer, fact->group);
        put_text(writer, " of account ");
    } else {
        put_text(writer, "Money limit of account ");
    }
    put_u64(writer, fact->account);
    put_text(writer, " is reached. Spending stays stopped.");
    put_holds_up(writer, fact);
}

void from_accounts_write_words(from_accounts_writer *writer, const from_accounts_fact *fact, uint16_t kind, bool until_known) {
    if (kind == NOTICE_KIND_LIMIT_USED_TOO_FAST || kind == NOTICE_KIND_LIMIT_USED_TOO_SLOWLY) {
        put_pace_words(writer, fact, kind, until_known);
    } else if (kind == NOTICE_KIND_LIMIT_USED_UP) {
        put_used_up_words(writer, fact, until_known);
    } else if (kind == NOTICE_KIND_LIMIT_EMPTY_EARLY) {
        put_empty_early_words(writer, fact, until_known);
    } else if (kind == NOTICE_KIND_RESET_UNUSED) {
        put_reset_unused_words(writer, fact, until_known);
    } else if (kind == NOTICE_KIND_MONEY_LIMIT_REACHED) {
        put_money_limit_words(writer, fact);
    } else {
        writer->failed = true;
    }
}

void from_accounts_write_choices(from_accounts_writer *writer, const notice_kind_row *row) {
    for (uint8_t index = 0; index < row->answers.count; index++) {
        put_text(writer, row->answers.words[index]);
        put_bytes(writer, "\n", 1);
    }
}
