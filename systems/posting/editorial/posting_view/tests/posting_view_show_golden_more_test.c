#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static posting_view_bench show_gold_more_bench;
static char show_gold_more_cyrillic[8193];

static void show_gold_more_expect(ctest_t *test, posting_view_show_kit_case which, const char *expected) {
    CHECK(test, posting_view_show_kit_open(&show_gold_more_bench));
    posting_view_show_kit_seed(which);
    CHECK(test, posting_view_show_kit_render(&show_gold_more_bench, which));
    CHECK_EQ_STR(test, show_gold_more_bench.rendered, expected);
}

static void show_gold_more_expect_err(ctest_t *test, posting_view_show_kit_case which, const char *expected) {
    CHECK(test, posting_view_show_kit_open(&show_gold_more_bench));
    posting_view_show_kit_seed(which);
    CHECK(test, posting_view_show_kit_render(&show_gold_more_bench, which));
    CHECK_EQ_U64(test, show_gold_more_bench.is_error, 1u);
    CHECK_EQ_STR(test, show_gold_more_bench.rendered, expected);
}

static void t_show_gold_more_withdrawn_online(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_WITHDRAWN_ONLINE,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: withdrawn, the message is still on the channel\n"
        "content_hash: 48b9abdd1ba5262cf3697d30000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/withdrawn-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Withdrawn Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: a7822ada3c400b775b9c106a98a9b96234aa904f199e507779c239caefd6e24e bytes=10\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live address=https://post.example.test/7\n"
        "text:\n"
        "Gone soon.");
}

static void t_show_gold_more_event_hidden(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_EVENT_HIDDEN,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: live\n"
        "content_hash: 03f87202cc9b2c0abc9f7e19000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/hidden-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "not sent: the event is not published in the calendar. Publish it there first. To post it after all, call withdraw, then "
        "edit, then approve, then schedule.\n"
        "title: Hidden Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 4a128c462a63b3e394961b514958ed151a1791d4be94bd2c3a14cb62d173a204 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live address=https://post.example.test/8\n"
        "text:\n"
        "Still online.");
}

static void t_show_gold_more_event_removed(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_EVENT_REMOVED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: withdrawn\n"
        "content_hash: 4d5b36c62ce1b20c9e0cd08a000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: none (the event has no page name)\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "not sent: posting does not hold this event; it may have been removed, or there was no room for it (it holds 64). Nothing"
        " goes out for it for now.\n"
        "title: (event removed)\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: f329ca64e628c7a59aba22be554653d1dde3e0919ad08a70ca348a089c398c26 bytes=14\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Removed event.");
}

static void t_show_gold_more_rejected(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_REJECTED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: rejected\n"
        "content_hash: e61e6fe275871db787c50881000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/rejected-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Rejected Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: ddb19c6950a009c31789b41aa8583371e1792f15a9934c686d5ee4775eabd864 bytes=10\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "No thanks.");
}

static void t_show_gold_more_no_destination(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_NO_DESTINATION,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "after approve: nothing goes out while no place is set for this post, `route_ids_set` sets one; when that is done in time"
        ", it still has to be scheduled\n"
        "content_hash: b90b1bdf8235acb434ed1317d392b4b38b27ed526cfa29f9a2a2490e6a510000\n"
        "button: none\n"
        "place: goes to nowhere yet, no place is set for this channel, as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Nowhere Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: a603b167e0416c735b9d61a9f59a4003be53355d5c8049d7917c8a7a6f2cbc58 bytes=19\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "No destination yet.");
}

static void t_show_gold_more_channel_stopped(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_CHANNEL_STOPPED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: waiting, the channel is stopped: the key is wrong or has expired\n"
        "content_hash: bfffab2cd1b1cf570b857399000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/stopped-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Stopped Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: b0cb4d24f17b0efb0761a75eae24803744fa0668c6cc958559ecbe837fbb3135 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=waiting, the channel is stopped: the key is wrong or has expired\n"
        "text:\n"
        "Stopped body.");
}

static void t_show_gold_more_channel_off(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_CHANNEL_OFF,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: waits, the channel is switched off\n"
        "content_hash: 04ee653b4728d0c565259957000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/off-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Off Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: d53cc28adcddfb20d26b2224b8ead60d9ccaecffe0c873321af4c50136ec2c1e bytes=9\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=waits, the channel is switched off\n"
        "text:\n"
        "Off body.");
}

static void t_show_gold_more_channel_manual(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_CHANNEL_MANUAL,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "after approve: it still has to be scheduled\n"
        "content_hash: 1422cddb74a78020a45066f0d392b4b34f036a5e54c1e3d16238d9e76a510000\n"
        "button: https://venue.example.test/manual-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Manual Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: e3bf1d2dbc4b011185788dd12524f0994dc611b29b2e34116db092e7a1f605d1 bytes=12\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Manual body.");
}

static void t_show_gold_more_no_text(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_NO_TEXT,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "needs: it has no text yet\n"
        "do: write its text with edit, then approve it\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "content_hash: 1e79805275a82bbc18086572000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/empty-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "cannot go out: the text of this post is empty. Call edit with text set to the whole text of the post, then approve, then"
        " schedule.\n"
        "title: Empty Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 bytes=0\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text: none\n");
}

static void t_show_gold_more_four_pictures_one_bad(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_FOUR_PICTURES_ONE_BAD,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "content_hash: ec75b1d2bd45bb54d98217ab000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/four-pics/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "cannot go out: a picture has no address under the picture base, so the post would go out without it. Change the pictures"
        " with edit, then approve, then schedule.\n"
        "title: Four Pics\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: f9b432b4f8bf7a653e43f2b331454b0615752a86a483830d1d674e13e5d83b46 bytes=14\n"
        "images: one,two,three,four\n"
        "image: one https://cdn.example.test/img/1.jpg\n"
        "image: two https://cdn.example.test/img/2.jpg\n"
        "image: three https://cdn.example.test/img/3.jpg\n"
        "image: four (no address)\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Four pictures.");
}

static const char SHOW_GOLD_MORE_PUBS_17_TEXT[] =
    "post: 10000000000000000000000000000001\n"
    "event: 20000000000000000000000000000001\n"
    "channel: 1\n"
    "lang: en\n"
    "revision: 17\n"
    "state: scheduled\n"
    "content_hash: d86c3f4362df3ab8524bd4b6000000004f036a5e54c1e3d16238d9e700000000\n"
    "button: https://venue.example.test/many-pubs/\n"
    "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
    "starts: Monday, 25 January 2027 at 08:00\n"
    "ends: Monday, 25 January 2027 at 10:00\n"
    "title: Many Pubs\n"
    "date: 2027-01-25 08:00\n"
    "channel_name: news\n"
    "text_blob: 1f7834b90d6e181ba921a91bea3ec21ffca1194c093e8129ea4fe36f9288ed19 bytes=15\n"
    "images: none\n"
    "cut: none\n"
    "publications:\n"
    "pub 30000000000000000000000000000001 rev=1 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000002 rev=2 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000003 rev=3 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000004 rev=4 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000005 rev=5 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000006 rev=6 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000007 rev=7 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000008 rev=8 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000009 rev=9 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000a rev=10 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000b rev=11 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000c rev=12 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000d rev=13 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000e rev=14 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 3000000000000000000000000000000f rev=15 ch=1 state=failed address=https://post.example.test/p\n"
    "pub 30000000000000000000000000000010 rev=16 ch=1 state=failed address=https://post.example.test/p\n"
    "more_publications=1\n"
    "text:\n"
    "Seventeen pubs.";

static void t_show_gold_more_pubs_17(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_PUBS_17, SHOW_GOLD_MORE_PUBS_17_TEXT);
}

static void t_show_gold_more_unknown_id(ctest_t *test) {
    show_gold_more_expect_err(test, SHOW_KIT_UNKNOWN_ID,
        "Not found: no post with that id.\n");
}

static void t_show_gold_more_taken_down_twice(ctest_t *test) {
    show_gold_more_expect(test, SHOW_KIT_TAKEN_DOWN_TWICE,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 2\n"
        "state: draft\n"
        "after approve: Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel\n"
        "content_hash: 9afdd324b05eac9734082879000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/again-show/\n"
        "place: changes the post that is live\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "online: this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is "
        "wrong. To correct it, approve this new text, then change it there by hand.\n"
        "online: the post was withdrawn and its message is being taken down.\n"
        "title: Again Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 76b7c448de654d546385a19e462e6b365cd2fac98a6b9b4702d092f9be213825 bytes=18\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live follow=delete_pending address=https://post.example.test/55\n"
        "text:\n"
        "Wanted again body.");
}

static void t_show_gold_more_more_cyrillic_8192(ctest_t *test) {
    uint8_t digest[32];
    char hex[65];
    CHECK(test, posting_view_show_kit_open(&show_gold_more_bench));
    posting_view_show_kit_seed(SHOW_KIT_CYRILLIC_8192);
    CHECK(test, posting_view_show_kit_render(&show_gold_more_bench, SHOW_KIT_CYRILLIC_8192));
    CHECK(test, sha256_of((const unsigned char *)show_gold_more_bench.rendered, show_gold_more_bench.rendered_len, digest));
    posting_view_bench_hex(digest, sizeof digest, hex);
    hex[64] = '\0';
    posting_view_show_kit_cyrillic(show_gold_more_cyrillic);
    CHECK_EQ_U64(test, show_gold_more_bench.rendered_len, 8947u);
    CHECK_EQ_STR(test, hex, "d7f7f1664ba79bff96a92bf6fbfcd308556303baa47b788a61acbd3ac0647290");
    CHECK(test, memcmp(show_gold_more_bench.rendered, "post: 10000000000000000000000000000001\n", 39u) == 0);
    CHECK(test, memcmp(show_gold_more_bench.rendered + show_gold_more_bench.rendered_len - 8192u, show_gold_more_cyrillic, 8192u) == 0);
}

CTEST_SUITE("posting_view_show_golden_more",
            {"withdrawn_online", t_show_gold_more_withdrawn_online},
            {"event_hidden", t_show_gold_more_event_hidden},
            {"event_removed", t_show_gold_more_event_removed},
            {"rejected", t_show_gold_more_rejected},
            {"no_destination", t_show_gold_more_no_destination},
            {"channel_stopped", t_show_gold_more_channel_stopped},
            {"channel_off", t_show_gold_more_channel_off},
            {"channel_manual", t_show_gold_more_channel_manual},
            {"no_text", t_show_gold_more_no_text},
            {"four_pictures_one_bad", t_show_gold_more_four_pictures_one_bad},
            {"pubs_17", t_show_gold_more_pubs_17},
            {"unknown_id", t_show_gold_more_unknown_id},
            {"taken_down_twice", t_show_gold_more_taken_down_twice},
            {"cyrillic_8192", t_show_gold_more_more_cyrillic_8192})
