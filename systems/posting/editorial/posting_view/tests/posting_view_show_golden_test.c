#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static posting_view_bench show_gold_bench;

static void show_gold_expect(ctest_t *test, posting_view_show_kit_case which, const char *expected) {
    CHECK(test, posting_view_show_kit_open(&show_gold_bench));
    posting_view_show_kit_seed(which);
    CHECK(test, posting_view_show_kit_render(&show_gold_bench, which));
    CHECK_EQ_STR(test, show_gold_bench.rendered, expected);
}

static void t_show_gold_draft_ready(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_DRAFT_READY,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "after approve: it still has to be scheduled\n"
        "content_hash: 165a4c382696aab66520007fd392b4b34f036a5e54c1e3d16238d9e76a510000\n"
        "button: https://venue.example.test/autumn-night/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Autumn Night\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 1475d62f6bc85b18f871085fc02281b430316463eeedb9857cd77f67c7af6b47 bytes=19\n"
        "images: poster,story\n"
        "image: poster https://cdn.example.test/img/poster.jpg\n"
        "image: story https://cdn.example.test/img/story.jpg\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Come hear the band.");
}

static void t_show_gold_draft_needs(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_DRAFT_NEEDS,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "needs: a picture is missing: this channel needs one, the post has none\n"
        "do: put the picture into the event's page in the calendar; the draft follows by itself, then approve it\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "content_hash: e8928113fbed0e6db758aeb3000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/night-one/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Night One\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 63a7d042507b4f20bba82396d3a20ee274ff9a7304970f0c34e049cbf8b60344 bytes=20\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Doors open at eight.");
}

static void t_show_gold_draft_two_short(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_DRAFT_TWO_SHORT,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: draft\n"
        "needs: a picture is missing: this channel needs at least 2, the post has 0\n"
        "do: put the picture into the event's page in the calendar; the draft follows by itself, then approve it\n"
        "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
        "content_hash: 8584227745ebb987225ed13a000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/two-pics/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Two Pics\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 864db8f410ae908fd0aaf6e3cc5332ba4edc6122e0078a7dfea00e094717ffa7 bytes=18\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Need two pictures.");
}

static const char SHOW_GOLD_DRAFT_TYPED_TEXT[] =
    "post: 10000000000000000000000000000001\n"
    "event: 20000000000000000000000000000001\n"
    "channel: 1\n"
    "lang: en\n"
    "revision: 1\n"
    "state: draft\n"
    "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
    "after approve: nothing, `approve` refuses this post now: post text is not valid UTF-8.\n"
    "content_hash: b3f3705d381763994e71c61b000000004f036a5e54c1e3d16238d9e700000000\n"
    "unseen: a sign nobody can see (U+0001, a control character) in line 4 after \" do=y\", and 1 more; they go out as they a"
    "re. To take them out, call edit with the text without them.\n"
    "button: https://venue.example.test/typed-slug/\n"
    "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
    "starts: Monday, 25 January 2027 at 08:00\n"
    "ends: Monday, 25 January 2027 at 10:00\n"
    "title: Title place: x state: posted do=y  \n"
    "date: 2027-01-25 08:00\n"
    "channel_name: news\n"
    "text_blob: 0fe8e4442f692d2cb0cb5b676c085d1f7e76b5f6d06d8eef85041bc226308207 bytes=41\n"
    "images: none\n"
    "cut: none\n"
    "publications: none\n"
    "written: by person 7 on Friday, 15 January 2027 at 08:00\n"
    "text:\n"
    "Line one\n"
    "place: x\n"
    "state: posted\n"
    " do=y  \xc0\xaf";

static void t_show_gold_draft_typed(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_DRAFT_TYPED, SHOW_GOLD_DRAFT_TYPED_TEXT);
}

static void t_show_gold_approved_planned(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_APPROVED_PLANNED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: due\n"
        "content_hash: db6455b5ab7db5aca85b171c000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/planned-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Planned Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: f735b035ee9c33afd559db9ac804cbb1f5889d072f4ce7e0a3f38b774a0d767c bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=due\n"
        "text:\n"
        "Planned body.");
}

static void t_show_gold_being_sent(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_BEING_SENT,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: waits, the bot takes no call for this channel now\n"
        "content_hash: 76c4a23fb144ec333288dc5d000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/sending-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Sending Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: c4511ece7bdb6811756b710ff0f9ac0731c02e67bae6a10580237a14db766434 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=waits, the bot takes no call for this channel now\n"
        "text:\n"
        "Sending body.");
}

static void t_show_gold_posted_address(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_POSTED_ADDRESS,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: live\n"
        "content_hash: 5eb107e47e88bee93597ea6e000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/live-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Live Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: b85b9a5a2309748d937c249d1b5bfcec4314aa0b154125a5295380acaaceddec bytes=10\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live address=https://post.example.test/42\n"
        "text:\n"
        "Live body.");
}

static void t_show_gold_failed(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_FAILED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: failed, remote refused\n"
        "not sent: remote refused\n"
        "do: withdraw it, call edit, approve it and schedule it again; or only withdraw it\n"
        "content_hash: 975b97a918ce41819f7af474000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/failed-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Failed Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 828f22d5e61817cf82640213ed29f7bdbc6e41de1cb73212de7038c6dab33f8b bytes=12\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=failed, remote refused\n"
        "text:\n"
        "Failed body.");
}

static void t_show_gold_unknown(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_UNKNOWN,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: unknown\n"
        "content_hash: c07b8b0efd06101668bc7722000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/unknown-show/\n"
        "place: sent to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Unknown Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 7fd7dad163a7dd1ac9bdd33865b32e96a7d3bed1f29ac87aec7e5d4529832bc5 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=unknown action=resolve"
        " reason=the channel gave no clear answer; the post may be online"
        " do=nothing yet: wait a minute, then call alerts again; it then names resolve to settle this\n"
        "text:\n"
        "Unknown body.");
}

static void t_show_gold_missed(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_MISSED,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 1\n"
        "state: missed, planned for 2027-01-15 07:00, not sent: the server was not running; it was more than 0 h late\n"
        "content_hash: 3fac2ced22addacad324bb9a000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/missed-show/\n"
        "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "title: Missed Show\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 4a0a1459afecf1cd4647f78c3165e97637738655a7ffba3ca62387a672864dd5 bytes=12\n"
        "images: none\n"
        "cut: none\n"
        "publications: none\n"
        "text:\n"
        "Missed body.");
}

static void t_show_gold_change_can_edit(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_CHANGE_CAN_EDIT,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 2\n"
        "state: draft\n"
        "after approve: Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel\n"
        "content_hash: cff4ec688bbce71dc027b216000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/live-edit/\n"
        "place: changes the post that is live\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "online: this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is "
        "wrong. To correct it, approve this new text, then change it there by hand.\n"
        "title: Live Edit\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 38eaeb310e1c9c34aeed2db56a122f14602ad554b81b924673c7b702f9cc4ec9 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live address=https://post.example.test/99\n"
        "text:\n"
        "Updated body.");
}

static void t_show_gold_change_no_edit(ctest_t *test) {
    show_gold_expect(test, SHOW_KIT_CHANGE_NO_EDIT,
        "post: 10000000000000000000000000000001\n"
        "event: 20000000000000000000000000000001\n"
        "channel: 1\n"
        "lang: en\n"
        "revision: 2\n"
        "state: draft\n"
        "after approve: Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel\n"
        "content_hash: 82dffdb83f01c9d7042b3543000000004f036a5e54c1e3d16238d9e700000000\n"
        "button: https://venue.example.test/live-edit/\n"
        "place: is not sent while the old post is online, because this channel cannot change that one\n"
        "starts: Monday, 25 January 2027 at 08:00\n"
        "ends: Monday, 25 January 2027 at 10:00\n"
        "online: this post is live and stays online as it is, also after the approval. Nothing has to be done unless the text online is "
        "wrong. To correct it, change it by hand in the channel, or withdraw this post, then edit, approve and schedule it to send a new one.\n"
        "title: Live Edit\n"
        "date: 2027-01-25 08:00\n"
        "channel_name: news\n"
        "text_blob: 38eaeb310e1c9c34aeed2db56a122f14602ad554b81b924673c7b702f9cc4ec9 bytes=13\n"
        "images: none\n"
        "cut: none\n"
        "publications:\n"
        "pub 5bff8bc9db682be8c4759018a575fbdb rev=1 ch=1 state=live address=https://post.example.test/99\n"
        "text:\n"
        "Updated body.");
}

CTEST_SUITE("posting_view_show_golden",
            {"draft_ready", t_show_gold_draft_ready},
            {"draft_needs", t_show_gold_draft_needs},
            {"draft_two_short", t_show_gold_draft_two_short},
            {"draft_typed", t_show_gold_draft_typed},
            {"approved_planned", t_show_gold_approved_planned},
            {"being_sent", t_show_gold_being_sent},
            {"posted_address", t_show_gold_posted_address},
            {"failed", t_show_gold_failed},
            {"unknown", t_show_gold_unknown},
            {"missed", t_show_gold_missed},
            {"change_can_edit", t_show_gold_change_can_edit},
            {"change_no_edit", t_show_gold_change_no_edit})
