#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/draft_event/draft_event.h"
#include "systems/posting/editorial/kept_words/kept_words.h"

enum { KEPT_START = 1800007200, KEPT_HOUR = 3600 };

static posting_content_state kept_content;
static char kept_room[2048];
static char kept_new_time[256];

static kept_words_case kept_case(const char *text) {
    const editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    memset(&kept_content, 0, sizeof kept_content);
    memcpy(&kept_content.zone, &zone, sizeof kept_content.zone);
    kept_content.has_zone = 1u;
    return (kept_words_case){.content = &kept_content, .text = core_str_from_cstr(text), .room = kept_new_time,
                             .room_cap = sizeof kept_new_time, .keep_free = 64, .start_before = KEPT_START,
                             .start_after = KEPT_START + KEPT_HOUR, .stale_reason = EDITORIAL_STALE_EVENT_CHANGED};
}

static const char *kept_says(const kept_words_case *kept, size_t cap) {
    posting_view_buf buf = {.data = kept_room, .cap = cap};
    memset(kept_room, 0, sizeof kept_room);
    kept_words_put(&buf, kept);
    return buf.overflow ? "" : kept_room;
}

static void t_kept_words_offer_the_same_text_with_the_new_time(ctest_t *test) {
    kept_words_case kept = kept_case("Doors at 12:00!");
    const char *shown = kept_says(&kept, sizeof kept_room - 1u);
    CHECK(test, strstr(shown, " Changed since: the start, from 12:00 to 13:00.\n") != NULL);
    CHECK(test, strstr(shown, "\n| Doors at 13:00!\n") != NULL);
    CHECK(test, strstr(shown, "the day changed") == NULL);
    kept.start_after = kept.start_before + (int64_t)24 * KEPT_HOUR;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "the day changed") != NULL);
    CHECK(test, strstr(kept_room, "the start, from Friday, ") != NULL);
}

static void t_kept_words_need_a_zone_for_a_new_time(ctest_t *test) {
    kept_words_case kept = kept_case("Doors at 12:00!");
    kept_content.has_zone = 0;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "edited_text_new_time") == NULL);
    CHECK(test, strstr(kept_room, "does not name the old start in numbers") != NULL);
}

static void t_kept_words_name_the_start_once(ctest_t *test) {
    kept_words_case kept = kept_case("Words");
    kept.changed = DRAFT_EVENT_CHANGED_CORE | DRAFT_EVENT_CHANGED_PRICES;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "the start or the end") == NULL);
    CHECK(test, strstr(kept_room, "; the tickets.\n") != NULL);
    kept.start_after = kept.start_before;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "Changed since: the start or the end; the tickets.\n") != NULL);
    kept.changed = 0;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "Changed since: the event, a picture or a setting.\n") != NULL);
}

static void t_kept_words_never_cut_a_text(ctest_t *test) {
    kept_words_case kept = kept_case("Doors at 12:00!");
    kept.keep_free = sizeof kept_room;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "| Doors") == NULL);
    kept = kept_case("Doors at 12:00!");
    kept.room_cap = 4;
    CHECK(test, strstr(kept_says(&kept, sizeof kept_room - 1u), "| Door") == NULL);
}

CTEST_SUITE("kept_words",
            {"offer_the_same_text_with_the_new_time", t_kept_words_offer_the_same_text_with_the_new_time},
            {"need_a_zone_for_a_new_time", t_kept_words_need_a_zone_for_a_new_time},
            {"name_the_start_once", t_kept_words_name_the_start_once},
            {"never_cut_a_text", t_kept_words_never_cut_a_text})
