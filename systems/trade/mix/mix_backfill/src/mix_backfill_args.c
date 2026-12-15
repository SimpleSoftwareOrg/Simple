#include "lib/view/argday/argday.h"
#include "systems/trade/mix/mix_backfill/src/mix_backfill_part.h"

enum { WINDOW_KEYS = 2 };

static const char *const window_names[WINDOW_KEYS] = {"from", "to"};

static const args_field from_field = {.name = "from", .missing = "from: required.",
                                      .wrong = "from: give a night as YYYY-MM-DD."};
static const args_field until_field = {.name = "to", .missing = "to: required.", .wrong = "to: give a night as YYYY-MM-DD."};

static void check_window(args_reader *reader, int32_t tonight, const mix_backfill_wanted *wanted) {
    if (args_failing(reader)) return;
    if (wanted->from_night > wanted->to_night) args_fail(reader, "from: must not be after to.");
    else if (mix_backfill_nights_in(wanted->from_night, wanted->to_night) == 0) args_fail(reader, "from and to: at most 92 nights.");
    else if (wanted->to_night >= tonight) args_fail(reader, "to: that night is not over yet.");
}

bool mix_backfill_parse(args_reader *reader, int32_t tonight, mix_backfill_wanted *wanted) {
    args_keys keys = {.names = window_names, .count = WINDOW_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    if (!args_known(reader, &keys)) return false;
    (void)argday_day_2000(reader, &from_field, &wanted->from_night);
    (void)argday_day_2000(reader, &until_field, &wanted->to_night);
    check_window(reader, tonight, wanted);
    return !args_failing(reader);
}
