#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum { MARK_START = 1800007200, MARK_CHANNEL = 3, MARK_RULE = 9, MARK_ROOM = 512 };

typedef struct mark_step {
    const char *what;
    void (*set)(uint8_t value);
    uint8_t marks;
    uint8_t why;
    uint8_t reserved[6];
} mark_step;

static posting_content_state mark_state;
static posting_content_approval mark_found;
static pictures_kit_list mark_list;
static _Alignas(8) unsigned char mark_room[MARK_ROOM];
static const uint8_t mark_post[EDITORIAL_ID_BYTES] = {9};

static void mark_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&mark_state, &head, payload);
    }
}

static void mark_text(uint16_t kind, const void *fixed, size_t fixed_len, const char *text) {
    size_t len = strlen(text);
    memcpy(mark_room, fixed, fixed_len);
    memcpy(mark_room + fixed_len, text, len);
    mark_fold(kind, mark_room, (uint32_t)(fixed_len + len));
}

static void mark_place(uint16_t route_id, const char *value) {
    editorial_route_ids_set ids = {.route_id = route_id, .channel = MARK_CHANNEL, .id_count = 1, .kinds = {1}};
    size_t len = strlen(value);
    memcpy(&ids.len_0, &len, sizeof ids.len_0);
    mark_text(EDITORIAL_ROUTE_IDS_SET, &ids, sizeof ids, value);
}

static void set_main_place(uint8_t value) {
    mark_place(0, value != 0 ? "-1000000002" : "-1000000001");
}

static void set_rule_place(uint8_t value) {
    mark_place(MARK_RULE, value != 0 ? "-1000000004" : "-1000000003");
}

static void set_rule(uint8_t value) {
    editorial_route_set rule = {.route_id = MARK_RULE, .channel = MARK_CHANNEL, .brand = 1, .kind_mask = 1, .enabled = value != 0 ? 0 : 1,
                                .lang = {'e', 'n'}, .flags = EDITORIAL_ROUTE_EXTRA_BRANDS};
    mark_fold(EDITORIAL_ROUTE_SET, &rule, sizeof rule);
}

static void set_story(uint8_t value) {
    editorial_route_story_set story = {.channel = MARK_CHANNEL, .story = value};
    mark_fold(EDITORIAL_ROUTE_STORY_SET, &story, sizeof story);
}

static void set_account(uint8_t value) {
    editorial_channel_account account = {.channel = MARK_CHANNEL, .account = value != 0 ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE};
    mark_fold(EDITORIAL_CHANNEL_ACCOUNT, &account, sizeof account);
}

static void set_event(uint8_t brand, uint8_t extra_brands, uint8_t kind) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    calendar_event_set event;
    pictures_kit_id(event_id, 1, true);
    event = posting_content_kit_event_fact(event_id, MARK_START);
    event.brand = brand;
    event.extra_brands = extra_brands;
    event.kind = kind;
    mark_fold(POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void set_event_brand(uint8_t value) {
    set_event(value != 0 ? 2 : 1, 0, 0);
}

static void set_event_extra_brand(uint8_t value) {
    set_event(2, value != 0 ? 0 : 1, 0);
}

static void set_event_kind(uint8_t value) {
    set_event(1, 0, value != 0 ? 1 : 0);
}

static void set_base(uint8_t value) {
    const char *base = value != 0 ? "https://media.example.test/" : "https://media.example.test/in/";
    editorial_image_base_set fact = {0};
    size_t len = strlen(base);
    memcpy(&fact.base_bytes, &len, sizeof fact.base_bytes);
    mark_text(EDITORIAL_IMAGE_BASE_SET, &fact, sizeof fact, base);
}

static void set_prefix(uint8_t value) {
    const char *prefix = value != 0 ? "as=png/" : "as=jpeg/";
    editorial_image_form_set fact = {.channel = MARK_CHANNEL};
    size_t len = strlen(prefix);
    memcpy(&fact.prefix_bytes, &len, sizeof fact.prefix_bytes);
    mark_text(EDITORIAL_IMAGE_FORM_SET, &fact, sizeof fact, prefix);
}

static void set_zone(uint8_t value) {
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = value != 0 ? 7200 : 10800, .dst_start_month = 3,
                                    .dst_start_hour_utc = 1, .dst_end_month = 10, .dst_end_hour_utc = 1};
    mark_fold(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
}

static void set_switch(uint8_t value) {
    editorial_channel_set channel = {.channel = MARK_CHANNEL, .mode = 1, .enabled = value != 0 ? 0 : 1, .lang_count = 1, .name_bytes = 4};
    mark_text(EDITORIAL_CHANNEL_SET, &channel, sizeof channel, "chan");
}

static const mark_step MARK_STEPS[] = {
    {.what = "main place", .set = set_main_place, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "place of the rule", .set = set_rule_place, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "rule on or off", .set = set_rule, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_NO_ROUTE},
    {.what = "account", .set = set_account, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "story", .set = set_story, .marks = POSTING_ROUTE_FORM_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "event brand", .set = set_event_brand, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_NO_ROUTE},
    {.what = "extra brand", .set = set_event_extra_brand, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_NO_ROUTE},
    {.what = "event kind", .set = set_event_kind, .marks = POSTING_ROUTE_PLACE_CHANGED, .why = POSTING_APPROVAL_NO_ROUTE},
    {.what = "picture base", .set = set_base, .marks = POSTING_ROUTE_BASE_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "picture prefix", .set = set_prefix, .marks = POSTING_ROUTE_PREFIX_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "time zone", .set = set_zone, .marks = POSTING_ROUTE_ZONE_CHANGED, .why = POSTING_APPROVAL_SETUP_CHANGED},
    {.what = "channel on or off", .set = set_switch, .marks = 0, .why = POSTING_APPROVAL_OK}
};

static void mark_open(ctest_t *test, bool has_event, uint8_t pictures) {
    editorial_post_drafted fact = {.event_start_utc = MARK_START, .revision = 1, .text_bytes = 4, .channel = MARK_CHANNEL,
                                   .brand = 1, .image_count = pictures, .lang = {'e', 'n'}, .images = "square"};
    memset(&mark_state, 0, sizeof mark_state);
    memcpy(fact.post_id, mark_post, sizeof fact.post_id);
    pictures_kit_id(fact.event_id, 1, has_event);
    if (has_event) set_event(1, 0, 0);
    for (size_t index = 0; index < sizeof MARK_STEPS / sizeof MARK_STEPS[0]; index++) {
        if (MARK_STEPS[index].set != set_event_extra_brand) MARK_STEPS[index].set(0);
    }
    pictures_kit_start(&mark_list, fact.event_id);
    pictures_kit_add(&mark_list, "square", "https://media.example.test/in/a.webp");
    mark_fold(has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET, mark_list.bytes, mark_list.len);
    CHECK(test, posting_content_kit_post(&mark_state, &fact, "Text"));
}

static uint8_t mark_why(void) {
    return posting_content_approval_of(&mark_state, mark_post, &mark_found) ? mark_found.send_why : 255;
}

static void t_every_change_stops_the_approved_post(ctest_t *test) {
    for (size_t index = 0; index < sizeof MARK_STEPS / sizeof MARK_STEPS[0]; index++) {
        const mark_step *step = &MARK_STEPS[index];
        mark_open(test, true, 1);
        set_rule_place(0);
        if (step->set == set_main_place) memset(&mark_state.places.route_slot_ids, 0, sizeof mark_state.places.route_slot_ids);
        step->set(0);
        CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
        CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
        step->set(0);
        CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
        CHECK_EQ_U64(test, mark_found.marks, 0);
        step->set(1);
        CHECK_EQ_STR(test, mark_why() == step->why ? step->what : "another cause", step->what);
        CHECK_EQ_U64(test, mark_found.marks, step->marks);
        step->set(0);
        CHECK_EQ_U64(test, mark_why(), step->marks == 0 ? POSTING_APPROVAL_OK : POSTING_APPROVAL_SETUP_CHANGED);
        CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
        CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    }
    CHECK_EQ_U64(test, posting_content_counts_of(&mark_state).unapplied, 0);
}

static void t_the_picture_marks_ask_only_posts_they_concern(ctest_t *test) {
    mark_open(test, true, 0);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    set_base(1);
    set_prefix(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    mark_open(test, false, 1);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    set_prefix(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    set_base(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_SETUP_CHANGED);
}

static void t_a_written_post_needs_no_rule(ctest_t *test) {
    mark_open(test, false, 0);
    set_rule_place(0);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    set_rule(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_SETUP_CHANGED);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
}

static void t_a_stale_post_is_approved_again_without_an_edit(ctest_t *test) {
    editorial_post_stale stale = {.revision = 1, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    memcpy(stale.post_id, mark_post, sizeof stale.post_id);
    mark_open(test, true, 0);
    set_rule_place(0);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    set_rule_place(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_SETUP_CHANGED);
    mark_fold(EDITORIAL_POST_STALE, &stale, sizeof stale);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_NOT_APPROVED);
    CHECK_EQ_U64(test, mark_found.lost_why, POSTING_APPROVAL_SETUP_CHANGED);
    CHECK_EQ_U64(test, mark_found.approve_again, 1);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    CHECK_EQ_U64(test, mark_found.approve_again, 0);
}

static void t_a_live_post_is_left_alone(ctest_t *test) {
    editorial_pub_due due = {.pub_id = {5}, .post_id = {9}, .revision = 1, .channel = MARK_CHANNEL, .mode = 1};
    editorial_pub_live live = {.pub_id = {5}};
    mark_open(test, true, 1);
    set_rule_place(0);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    mark_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    mark_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
    set_rule_place(1);
    set_base(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    set_rule(1);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
}

static void set_ids(const char *chat, const char *base) {
    const char *const values[2] = {chat, base};
    editorial_route_ids_set ids = {.channel = MARK_CHANNEL};
    char both[64] = "";
    size_t used = 0;
    for (size_t index = 0; index < 2u; index++) {
        const size_t len = strlen(values[index]);
        if (len == 0u) continue;
        memcpy(both + used, values[index], len);
        memcpy(ids.id_count == 0 ? &ids.len_0 : &ids.len_1, &len, sizeof ids.len_0);
        ids.kinds[ids.id_count] = index == 0u ? EDITORIAL_ROUTE_ID_CHAT : EDITORIAL_ROUTE_ID_OTHER;
        ids.id_count++;
        used += len;
    }
    mark_text(EDITORIAL_ROUTE_IDS_SET, &ids, sizeof ids, both);
}

static void mark_open_with_a_button(ctest_t *test) {
    calendar_put_name slug = {.text_bytes = 4};
    mark_open(test, true, 0);
    memset(&mark_state.places.route_slot_ids, 0, sizeof mark_state.places.route_slot_ids);
    pictures_kit_id(slug.event_id, 1, true);
    mark_text(POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, &slug, sizeof slug, "gala");
    set_ids("-1000000001", "https://www.example.test/");
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_OK);
    CHECK_EQ_U64(test, mark_found.current.status, POSTING_CONTENT_BUTTON_ADDRESS);
}

static void t_a_place_that_goes_away_is_the_cause_not_the_button(ctest_t *test) {
    editorial_post_stale stale = {.revision = 1, .reason = EDITORIAL_STALE_RULE_CHANGED};
    memcpy(stale.post_id, mark_post, sizeof stale.post_id);
    mark_open_with_a_button(test);
    set_ids("", "");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_SETUP_CHANGED);
    CHECK_EQ_U64(test, mark_found.edit_why, POSTING_APPROVAL_BUTTON_CHANGED);
    mark_fold(EDITORIAL_POST_STALE, &stale, sizeof stale);
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_NOT_APPROVED);
    CHECK_EQ_U64(test, mark_found.lost_why, POSTING_APPROVAL_SETUP_CHANGED);
    CHECK_EQ_U64(test, mark_found.approve_again, 1);
    CHECK_EQ_U64(test, posting_content_counts_of(&mark_state).unapplied, 0);
}

static void t_a_button_that_changes_alone_stays_the_cause(ctest_t *test) {
    mark_open_with_a_button(test);
    set_ids("-1000000001", "");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_BUTTON_CHANGED);
    mark_open_with_a_button(test);
    set_ids("-1000000001", "https://new.example.test/");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_BUTTON_CHANGED);
    mark_open_with_a_button(test);
    set_ids("-1000000002", "https://new.example.test/");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_BUTTON_CHANGED);
}

static void t_the_place_away_does_not_hide_another_address(ctest_t *test) {
    mark_open_with_a_button(test);
    set_ids("", "https://www.example.test/");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_SETUP_CHANGED);
    mark_open_with_a_button(test);
    set_ids("", "https://new.example.test/");
    CHECK_EQ_U64(test, mark_why(), POSTING_APPROVAL_BUTTON_CHANGED);
}

static void mark_go_live(ctest_t *test) {
    editorial_pub_due due = {.due_utc = 1000, .pub_id = {5}, .post_id = {9}, .revision = 1, .channel = MARK_CHANNEL, .mode = 1};
    editorial_pub_live live = {.pub_id = {5}, .remote_id_bytes = 2};
    mark_open(test, true, 1);
    set_rule_place(0);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    mark_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    mark_text(EDITORIAL_PUB_LIVE, &live, sizeof live, "42");
}

static void mark_moves_are(ctest_t *test, uint8_t pub, uint8_t place_moved, uint8_t message_moved) {
    static posting_content_view view;
    const uint8_t pub_id[EDITORIAL_ID_BYTES] = {pub};
    CHECK(test, posting_content_lookup(&mark_state, pub_id, &view));
    CHECK_EQ_U64(test, view.place_moved, place_moved);
    CHECK_EQ_U64(test, view.message_moved, message_moved);
}

static void t_the_view_says_that_the_message_has_moved(ctest_t *test) {
    mark_go_live(test);
    CHECK_EQ_U64(test, mark_state.pubs[0].remote_id_bytes, 2);
    mark_moves_are(test, 5, 0, 0);
    set_rule_place(1);
    mark_moves_are(test, 5, 1, 1);
    set_rule_place(0);
    mark_moves_are(test, 5, 0, 0);
    set_rule_place(1);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    mark_moves_are(test, 5, 0, 1);
    set_rule_place(0);
    mark_moves_are(test, 5, 1, 0);
}

static void t_an_edit_asks_for_the_place_of_the_message_it_changes(ctest_t *test) {
    editorial_pub_due edit = {.pub_id = {6}, .post_id = {9}, .revision = 1, .channel = MARK_CHANNEL, .mode = 1};
    mark_go_live(test);
    mark_fold(EDITORIAL_PUB_DUE, &edit, sizeof edit);
    mark_moves_are(test, 6, 0, 0);
    set_rule_place(1);
    CHECK(test, posting_content_kit_approve(&mark_state, mark_post));
    mark_moves_are(test, 6, 0, 1);
    memset(&mark_state.pubs[0].remote_id_bytes, 0, sizeof mark_state.pubs[0].remote_id_bytes);
    set_rule_place(1);
    mark_moves_are(test, 6, 0, 1);
}

static void t_an_older_text_keeps_the_place_of_its_rule(ctest_t *test) {
    static posting_content_view view;
    const uint8_t pub_id[EDITORIAL_ID_BYTES] = {5};
    mark_go_live(test);
    mark_state.posts[0].revision = 2;
    CHECK(test, posting_content_lookup(&mark_state, pub_id, &view));
    CHECK(test, core_str_eq(posting_content_find_route_id(&view, EDITORIAL_ROUTE_ID_CHAT), core_str_from_cstr("-1000000003")));
    CHECK_EQ_U64(test, view.message_moved, 0);
    mark_state.posts[0].used = 0;
    CHECK(test, posting_content_lookup(&mark_state, pub_id, &view));
    CHECK_EQ_U64(test, view.message_moved, 1);
}

static uint8_t mark_account(ctest_t *test) {
    static posting_content_view view;
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {5};
    CHECK(test, posting_content_lookup(&mark_state, pub_id, &view));
    return view.account;
}

static void t_a_publication_names_the_account_of_its_channel(ctest_t *test) {
    editorial_pub_due due = {.pub_id = {5}, .post_id = {9}, .revision = 1, .channel = MARK_CHANNEL, .mode = 1};
    const editorial_channel_account bad[] = {{.channel = 0, .account = 1}, {.channel = 17, .account = 1}, {.channel = MARK_CHANNEL},
                                             {.channel = MARK_CHANNEL, .account = 3}, {.channel = MARK_CHANNEL, .account = 1, .reserved = {1}}};
    mark_open(test, true, 0);
    mark_state.places.channel_account[MARK_CHANNEL - 1] = 0;
    mark_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    CHECK_EQ_U64(test, mark_account(test), EDITORIAL_ACCOUNT_LIVE);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) mark_fold(EDITORIAL_CHANNEL_ACCOUNT, &bad[index], sizeof bad[index]);
    CHECK_EQ_U64(test, posting_content_counts_of(&mark_state).unapplied, 5);
    CHECK_EQ_U64(test, mark_account(test), EDITORIAL_ACCOUNT_LIVE);
    set_account(1);
    CHECK_EQ_U64(test, mark_account(test), EDITORIAL_ACCOUNT_TEST);
    set_account(0);
    CHECK_EQ_U64(test, mark_account(test), EDITORIAL_ACCOUNT_LIVE);
}

CTEST_SUITE("posting_content_marks",
            {"a_publication_names_the_account_of_its_channel", t_a_publication_names_the_account_of_its_channel},
            {"the_view_says_that_the_message_has_moved", t_the_view_says_that_the_message_has_moved},
            {"an_edit_asks_for_the_place_of_the_message_it_changes", t_an_edit_asks_for_the_place_of_the_message_it_changes},
            {"an_older_text_keeps_the_place_of_its_rule", t_an_older_text_keeps_the_place_of_its_rule},
            {"a_place_that_goes_away_is_the_cause_not_the_button", t_a_place_that_goes_away_is_the_cause_not_the_button},
            {"a_button_that_changes_alone_stays_the_cause", t_a_button_that_changes_alone_stays_the_cause},
            {"the_place_away_does_not_hide_another_address", t_the_place_away_does_not_hide_another_address},
            {"every_change_stops_the_approved_post", t_every_change_stops_the_approved_post},
            {"the_picture_marks_ask_only_posts_they_concern", t_the_picture_marks_ask_only_posts_they_concern},
            {"a_written_post_needs_no_rule", t_a_written_post_needs_no_rule},
            {"a_stale_post_is_approved_again_without_an_edit", t_a_stale_post_is_approved_again_without_an_edit},
            {"a_live_post_is_left_alone", t_a_live_post_is_left_alone})
