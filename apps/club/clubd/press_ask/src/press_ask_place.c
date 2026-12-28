#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/posting/editorial/schedule/schedule.h"

enum { PRESS_ASK_COUNT_BYTES = 24 };

typedef struct press_ask_tally {
    uint32_t same;
    uint32_t all;
} press_ask_tally;

static press_ask_tally press_ask_count_places(const posting_content_state *content, uint8_t channel,
                                              const uint8_t place[POSTING_ROUTE_PLACE_BYTES]) {
    press_ask_tally tally = {0};
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *post = &content->posts[index];
        if (post->used == 0u || post->channel != channel || post->setup.route.has_place == 0u) continue;
        tally.all++;
        if (memcmp(post->setup.route.place, place, POSTING_ROUTE_PLACE_BYTES) == 0) tally.same++;
    }
    return tally;
}

static void press_ask_add_count(press_ask_out *out, uint32_t count) {
    char digits[PRESS_ASK_COUNT_BYTES];
    core_buf_t buffer;
    if (!core_buf_init(&buffer, digits, sizeof digits)) {
        out->lost = true;
        return;
    }
    core_buf_put_u64(&buffer, count);
    press_ask_add(out, core_buf_str(&buffer));
}

static void press_ask_put_goes(press_ask_out *out, const press_ask_sheet *sheet) {
    core_str_t row;
    press_ask_add_words(out, "Goes to: ");
    press_ask_add(out, sheet->question.channel);
    if (press_ask_find_row(sheet->question.rows, "place: ", &row)) {
        press_ask_add_words(out, ", ");
        press_ask_add(out, row);
    }
    if (sheet->found.route.has_place != 0u) press_ask_add_mark(out, sheet->found.route.place);
    press_ask_end_line(out);
}

static void press_ask_put_all(press_ask_out *out, const char *lead, uint32_t all) {
    press_ask_add_words(out, lead);
    if (all == 1u) {
        press_ask_add_words(out, "the one earlier approved post");
    } else {
        press_ask_add_words(out, "all ");
        press_ask_add_count(out, all);
        press_ask_add_words(out, " earlier approved posts");
    }
    press_ask_add_words(out, " on this channel.");
}

static void press_ask_put_some(press_ask_out *out, press_ask_tally tally) {
    press_ask_add_words(out, "Destination: ");
    press_ask_add_count(out, tally.same);
    press_ask_add_words(out, " of ");
    press_ask_add_count(out, tally.all);
    press_ask_add_words(out, " earlier approved posts on this channel have the same one.");
}

static void press_ask_put_before(press_ask_out *out, press_ask_tally tally) {
    if (tally.all == 0u) {
        press_ask_add_words(out, "Destination: the first yes on this channel that Simple remembers. Check where it goes.");
    } else if (tally.same == tally.all) {
        press_ask_put_all(out, "Destination: the same as for ", tally.all);
    } else if (tally.same == 0u) {
        press_ask_put_all(out, "Destination: ANOTHER one than for ", tally.all);
        press_ask_add_words(out, " Check where it goes.");
    } else {
        press_ask_put_some(out, tally);
    }
    press_ask_end_line(out);
}

press_ask_bot press_ask_bot_of(const posting_view_facts *facts, const press_ask_sheet *sheet) {
    if (schedule_channel_mode(facts->schedule, sheet->question.channel_number) != EDITORIAL_MODE_API) return PRESS_ASK_BY_HAND;
    return sheet->found.route.is_test != 0u ? PRESS_ASK_TEST_BOT : PRESS_ASK_REAL_BOT;
}

void press_ask_place(press_ask_out *out, const posting_view_facts *facts, const press_ask_sheet *sheet) {
    static const char *const bots[PRESS_ASK_BOTS] = {"Bot: none, a person posts it by hand", "Bot: the TEST bot", "Bot: the REAL bot"};
    press_ask_put_goes(out, sheet);
    press_ask_add_words(out, bots[press_ask_bot_of(facts, sheet)]);
    press_ask_end_line(out);
    if (sheet->found.route.has_place == 0u) return;
    press_ask_put_before(out, press_ask_count_places(facts->content, sheet->question.channel_number, sheet->found.route.place));
}
