#include "lib/view/argday/argday.h"
#include "systems/trade/mix/mix_backfill/src/mix_backfill_part.h"

enum { WINDOW_KEYS = 4 };

static const char *const window_names[WINDOW_KEYS] = {"from_date", "to_date", "from", "to"};

static const args_field from_field = {.name = "from_date", .missing = "from_date: required.",
                                      .wrong = "from_date: give a night as YYYY-MM-DD."};
static const args_field until_field = {.name = "to_date", .missing = "to_date: required.",
                                       .wrong = "to_date: give a night as YYYY-MM-DD."};

static void check_window(args_reader *reader, int32_t tonight, const mix_backfill_wanted *wanted) {
    if (args_failing(reader)) return;
    if (wanted->from_night > wanted->to_night) args_fail(reader, "from_date: must not be after to_date.");
    else if (mix_backfill_nights_in(wanted->from_night, wanted->to_night) == 0) args_fail(reader, "from_date and to_date: at most 92 nights.");
    else if (wanted->to_night >= tonight) args_fail(reader, "to_date: that night is not over yet.");
}

bool mix_backfill_parse(args_reader *reader, int32_t tonight, mix_backfill_wanted *wanted) {
    args_keys keys = {.names = window_names, .count = WINDOW_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    args_field first;
    args_field last;
    args_known(reader, &keys);
    if (args_failing(reader)) return false;
    first = args_old_spelling(reader, &from_field, "from");
    last = args_old_spelling(reader, &until_field, "to");
    if (argday_day_2000(reader, &first, &wanted->from_night) == ARGS_FAILED) return false;
    if (argday_day_2000(reader, &last, &wanted->to_night) == ARGS_FAILED) return false;
    check_window(reader, tonight, wanted);
    return !args_failing(reader);
}
