#include "lib/base/core/units.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

static void say_place(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, "the place this post goes to was changed");
    if (item->found->place_changed_us <= 0 || !approval_words_has_zone(item->content)) return;
    posting_view_buf_cstr(buf, " on ");
    approval_words_moment(buf, item->content, item->found->place_changed_us / CORE_MICROS_PER_SECOND);
}

static void say_form(posting_view_buf *buf, const approval_words_case *item) {
    if (item->found->approved_story == item->found->route.is_story) {
        posting_view_buf_cstr(buf, "this channel was switched between story and feed post and back");
        return;
    }
    posting_view_buf_cstr(buf, item->found->route.is_story != 0 ? "it would now go out as a story, not a feed post"
                                                                : "it would now go out as a feed post, not a story");
}

static void say_base(posting_view_buf *buf, const approval_words_case *item) {
    (void)item;
    posting_view_buf_cstr(buf, "the picture folder was changed");
}

static void say_zone(posting_view_buf *buf, const approval_words_case *item) {
    (void)item;
    posting_view_buf_cstr(buf, "the time zone was changed");
}

static void say_prefix(posting_view_buf *buf, const approval_words_case *item) {
    (void)item;
    posting_view_buf_cstr(buf, "the prefix of this channel's picture addresses was changed");
}

static void say_week(posting_view_buf *buf, const approval_words_case *item) {
    (void)item;
    posting_view_buf_cstr(buf, "an event that it follows was changed");
}

typedef struct setup_word {
    void (*say)(posting_view_buf *buf, const approval_words_case *item);
    uint8_t mark;
    uint8_t reserved[7];
} setup_word;

static const setup_word SETUP_WORDS[] = {
    {.say = say_place, .mark = POSTING_ROUTE_PLACE_CHANGED},
    {.say = say_form, .mark = POSTING_ROUTE_FORM_CHANGED},
    {.say = say_base, .mark = POSTING_ROUTE_BASE_CHANGED},
    {.say = say_prefix, .mark = POSTING_ROUTE_PREFIX_CHANGED},
    {.say = say_zone, .mark = POSTING_ROUTE_ZONE_CHANGED},
    {.say = say_week, .mark = POSTING_ROUTE_WEEK_CHANGED}
};

void approval_words_setup(posting_view_buf *buf, const approval_words_case *item) {
    bool first = true;
    posting_view_buf_cstr(buf, "after this post was approved, ");
    for (uint32_t index = 0; index < sizeof SETUP_WORDS / sizeof SETUP_WORDS[0]; index++) {
        if ((item->found->marks & SETUP_WORDS[index].mark) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, "; ");
        SETUP_WORDS[index].say(buf, item);
        first = false;
    }
    if (first) posting_view_buf_cstr(buf, "the channel's setup was changed");
    posting_view_buf_raw(buf, ".", 1u);
}

__attribute__((noinline)) static bool say_on_its_own(posting_view_buf *buf, const posting_content_state *content,
                                                     const uint8_t *post_id, const posting_content_approval *found) {
    approval_words_case item = {.post_id = post_id, .content = content, .found = found};
    item.why = approval_words_why(found, EDITORIAL_POST_STALE_STATE);
    if (item.why != POSTING_APPROVAL_SETUP_CHANGED && item.why != POSTING_APPROVAL_OLD_CAME) return false;
    approval_words_put_why(buf, &item);
    posting_view_buf_cstr(buf, " approve_period does not take such a post: call show, then approve it on its own.\n");
    return true;
}

bool approval_words_on_its_own(posting_view_buf *buf, const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, post_id, &found) || found.approve_again == 0) return false;
    return say_on_its_own(buf, content, post_id, &found);
}

static void put_brand(posting_view_buf *buf, uint8_t brand) {
    posting_view_buf_cstr(buf, "brand ");
    posting_view_buf_u64(buf, brand);
}

void approval_words_other_brands(posting_view_buf *buf, const posting_content_approval *found) {
    bool first = true;
    posting_view_buf_cstr(buf, "this channel has places for ");
    for (uint8_t brand = 1; brand <= POSTING_ROUTE_BRANDS; brand++) {
        if (((found->route.other_brands >> (brand - 1u)) & 1u) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, ", ");
        put_brand(buf, brand);
        first = false;
    }
    posting_view_buf_cstr(buf, ", but none for ");
    put_brand(buf, found->subject.brand);
    posting_view_buf_cstr(buf, "; set one, or choose another channel. To use the channel's main place, give ");
    put_brand(buf, found->subject.brand);
    posting_view_buf_cstr(buf, " a rule with that place.");
}
