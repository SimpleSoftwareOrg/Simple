#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { NOWHERE_CHANNEL = 2, NOWHERE_ROUTE = 7, NOWHERE_ROOM = 512 };

typedef void (*nowhere_say)(posting_view_buf *buf, const approval_words_post *post);

static posting_content_state nowhere_content;
static char nowhere_room[NOWHERE_ROOM];

static bool nowhere_says(nowhere_say say, const char *expected) {
    posting_view_buf buf = {.data = nowhere_room, .cap = sizeof nowhere_room};
    const approval_words_post post = {.content = &nowhere_content, .post_id = nowhere_content.posts[0].post_id, .channel = NOWHERE_CHANNEL};
    say(&buf, &post);
    return !buf.overflow && core_str_eq((core_str_t){nowhere_room, buf.used}, core_str_from_cstr(expected));
}

static void nowhere_open(ctest_t *test) {
    editorial_post_drafted fact = {.event_start_utc = 1800007200, .revision = 1, .text_bytes = 4, .channel = NOWHERE_CHANNEL,
                                   .brand = 1, .post_id = {9}, .event_id = {5}, .lang = {'e', 'n'}};
    memset(&nowhere_content, 0, sizeof nowhere_content);
    CHECK(test, posting_content_kit_event(&nowhere_content, fact.event_id, fact.event_start_utc));
    CHECK(test, posting_content_kit_post(&nowhere_content, &fact, "Text"));
    nowhere_content.channels[NOWHERE_CHANNEL - 1].has_desc = 1;
    nowhere_content.channels[NOWHERE_CHANNEL - 1].desc =
        (editorial_channel_desc){.channel = NOWHERE_CHANNEL, .mode = EDITORIAL_MODE_API, .service = 1, .enabled = 1};
    nowhere_content.places.routes[3] = (posting_route_row){.used = 1, .enabled = 1, .channel = NOWHERE_CHANNEL, .route_id = NOWHERE_ROUTE,
                                                           .brand = 1, .kind_mask = 1, .lang = "en"};
}

static void nowhere_give_ids(uint8_t kind) {
    nowhere_content.places.route_slot_ids[3] = (posting_route_ids){.present = 1, .count = 1, .channel = NOWHERE_CHANNEL,
                                                                   .route_id = NOWHERE_ROUTE, .items = {{.kind = kind, .len = 1, .value = {'x'}}}};
}

static void t_a_channel_without_a_default_is_named(ctest_t *test) {
    nowhere_open(test);
    CHECK(test, nowhere_says(approval_words_put_nowhere,
                             "This post goes nowhere yet and is not sent: channel 2 has no default destination. An owner sets it with"
                             " route_ids_set, route_id 0 and channel 2; the approval then still holds. If the post gets a button with it, the approval ends,"
                             " and `waiting` names the post again.\n"));
    CHECK(test, nowhere_says(approval_words_put_nowhere_note,
                             "; it goes nowhere yet: channel 2 has no default destination. An owner sets it with route_ids_set, route_id 0"
                             " and channel 2"));
    CHECK(test, nowhere_says(approval_words_nowhere_step,
                             "this post goes nowhere: channel 2 has no default destination action=route_ids_set route_id=0 channel=2"
                             " do=set it with route_ids_set, route_id 0 and channel 2, then the post goes out at its time"));
}

static void t_a_post_without_an_event_never_gets_a_button(ctest_t *test) {
    nowhere_open(test);
    nowhere_content.events[0].used = 0;
    memset(nowhere_content.posts[0].event_id, 0, sizeof nowhere_content.posts[0].event_id);
    CHECK(test, nowhere_says(approval_words_put_nowhere,
                             "This post goes nowhere yet and is not sent: channel 2 has no default destination. An owner sets it with"
                             " route_ids_set, route_id 0 and channel 2; the approval then still holds.\n"));
}

static void t_a_post_that_lost_its_place_is_approved_after_it(ctest_t *test) {
    nowhere_open(test);
    CHECK(test, nowhere_says(approval_words_nowhere_again,
                             "this post goes nowhere: channel 2 has no default destination action=route_ids_set route_id=0 channel=2"
                             " do=set it with route_ids_set, route_id 0 and channel 2, then look at it with show, approve it and schedule it"
                             " again; or withdraw it"));
}

static void t_a_post_on_its_way_is_not_promised(ctest_t *test) {
    nowhere_open(test);
    CHECK(test, nowhere_says(approval_words_nowhere_too_late,
                             "this post goes nowhere: channel 2 has no default destination action=route_ids_set route_id=0 channel=2"
                             " do=set it with route_ids_set, route_id 0 and channel 2; this post is on its way already and fails all the"
                             " same: then withdraw it, call edit, approve it and schedule it again"));
}

static void t_a_post_of_a_waiting_week_is_not_promised(ctest_t *test) {
    nowhere_open(test);
    CHECK(test, nowhere_says(approval_words_nowhere_held,
                             "this post goes nowhere: channel 2 has no default destination action=route_ids_set route_id=0 channel=2"
                             " do=set it with route_ids_set, route_id 0 and channel 2; the post also waits for the other posts of its week"));
}

static void t_a_route_with_ids_but_no_destination_is_named(ctest_t *test) {
    nowhere_open(test);
    nowhere_give_ids(EDITORIAL_ROUTE_ID_OTHER);
    CHECK(test, nowhere_says(approval_words_nowhere_step,
                             "this post goes nowhere: route 7 of channel 2 has ids, but no destination action=route_ids_set route_id=7"
                             " channel=2 do=set it with route_ids_set, route_id 7 and channel 2, then the post goes out at its time"));
}

static void t_a_post_with_a_destination_says_nothing(ctest_t *test) {
    static const nowhere_say SAYS[] = {approval_words_put_nowhere, approval_words_put_nowhere_note, approval_words_nowhere_step,
                                       approval_words_nowhere_held, approval_words_nowhere_too_late,
                                       approval_words_nowhere_again};
    nowhere_open(test);
    nowhere_give_ids(EDITORIAL_ROUTE_ID_CHAT);
    for (size_t index = 0; index < sizeof SAYS / sizeof SAYS[0]; index++) CHECK(test, nowhere_says(SAYS[index], ""));
}

static void t_nowhere_a_change_names_its_own_channel(ctest_t *test) {
    posting_view_buf buf = {.data = nowhere_room, .cap = sizeof nowhere_room};
    approval_words_nowhere_change(&buf, 5u, 7u);
    CHECK(test, core_str_eq((core_str_t){nowhere_room, buf.used},
                            core_str_from_cstr("; route 7 of channel 5 has ids, but no destination action=route_ids_set route_id=7 channel=5"
                                               " do=set it with route_ids_set, route_id 7 and channel 5, to the one it had when the post went out")));
}

CTEST_SUITE("approval_nowhere",
            {"a_change_names_its_own_channel", t_nowhere_a_change_names_its_own_channel},
            {"a_channel_without_a_default_is_named", t_a_channel_without_a_default_is_named},
            {"a_post_without_an_event_never_gets_a_button", t_a_post_without_an_event_never_gets_a_button},
            {"a_post_that_lost_its_place_is_approved_after_it", t_a_post_that_lost_its_place_is_approved_after_it},
            {"a_post_on_its_way_is_not_promised", t_a_post_on_its_way_is_not_promised},
            {"a_post_of_a_waiting_week_is_not_promised", t_a_post_of_a_waiting_week_is_not_promised},
            {"a_route_with_ids_but_no_destination_is_named", t_a_route_with_ids_but_no_destination_is_named},
            {"a_post_with_a_destination_says_nothing", t_a_post_with_a_destination_says_nothing})
