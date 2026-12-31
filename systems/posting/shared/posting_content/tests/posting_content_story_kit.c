#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/tests/posting_content_story_kit.h"

#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum { STORY_MICROS = 1000000, STORY_HOUR = 3600, STORY_RULES = 6 };

static posting_content_state story_state;
static simrng_t story_random;
static uint64_t story_seq;
static uint32_t story_revisions[STORY_KIT_POSTS];

uint32_t story_kit_below(uint32_t count) {
    return testfit_u32(simrng_below(&story_random, count));
}

int64_t story_kit_now_utc(void) {
    return STORY_KIT_START + (int64_t)story_seq * 60;
}

posting_content_state *story_kit_state(void) {
    return &story_state;
}

void story_kit_post_id(uint32_t number, uint8_t out[EDITORIAL_ID_BYTES]) {
    const uint8_t last = testfit_u8(number + 1u);
    memset(out, 0x40, EDITORIAL_ID_BYTES);
    out[EDITORIAL_ID_BYTES - 1] = last;
}

uint32_t story_kit_number(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return post_id[EDITORIAL_ID_BYTES - 1] - 1u;
}

static ev_head story_head(uint16_t kind, uint32_t len) {
    return (ev_head){.len = len, .kind = kind, .seq = ++story_seq, .time_us = story_kit_now_utc() * STORY_MICROS};
}

static uint8_t small(uint32_t count) {
    return testfit_u8(story_kit_below(count));
}

static uint8_t any_channel(void) {
    return testfit_u8(1u + story_kit_below(STORY_KIT_CHANNELS));
}

static void step_text(void) {
    static const char *const texts[3] = {"One text", "Another", "A third text"};
    const char *text = texts[story_kit_below(3)];
    const uint32_t number = story_kit_below(STORY_KIT_POSTS);
    editorial_post_drafted fact = {.event_start_utc = STORY_KIT_START + 90 * STORY_HOUR, .revision = ++story_revisions[number],
                                   .channel = testfit_u8(1u + number % STORY_KIT_CHANNELS), .brand = 1, .image_count = small(2),
                                   .lang = {'e', 'n'}, .images = "square"};
    const size_t len = strlen(text);
    ev_head head;
    ev_bytes tail = {.bytes = (const unsigned char *)text, .len = testfit_u32(len)};
    memcpy(&fact.text_bytes, &len, sizeof fact.text_bytes);
    story_kit_post_id(number, fact.post_id);
    pictures_kit_id(fact.event_id, testfit_u8(number + 1u), number % 8u != 0);
    head = story_head(EDITORIAL_POST_DRAFTED, testfit_u32(sizeof fact + len));
    posting_content_book_on_draft(&story_state, &head, &fact, tail);
}

static void step_approve(void) {
    editorial_post_approved fact = {.person = 9};
    const uint32_t number = story_kit_below(STORY_KIT_POSTS);
    ev_head head;
    story_kit_post_id(number, fact.post_id);
    fact.revision = story_revisions[number];
    if (fact.revision == 0 || !posting_content_kit_hash(&story_state, fact.post_id, fact.content_hash)) return;
    head = story_head(EDITORIAL_POST_APPROVED, sizeof fact);
    posting_content_book_on_appr(&story_state, &head, &fact);
}

static void any_event(uint8_t out[CALENDAR_ID_BYTES]) {
    pictures_kit_id(out, testfit_u8(1u + story_kit_below(STORY_KIT_POSTS)), true);
}

static void step_event(void) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    calendar_event_set event;
    any_event(event_id);
    event = posting_content_kit_event_fact(event_id, STORY_KIT_START + (int64_t)story_kit_below(200) * STORY_HOUR);
    event.brand = testfit_u8(1u + story_kit_below(2));
    event.kind = small(2);
    ev_head head;
    if (story_kit_below(8) == 0) event.status = POSTING_CONTENT_STATUS_CANCELLED;
    head = story_head(POSTING_FOREIGN_CALENDAR_EVENT_SET, sizeof event);
    posting_content_book_on_eset(&story_state, &head, &event);
}

static void put_event_text(bool is_slug, const char *text) {
    calendar_put_name name = {0};
    const size_t len = strlen(text);
    const uint16_t kind = is_slug ? POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED : POSTING_FOREIGN_CALENDAR_EVENT_NAMED;
    ev_head head = story_head(kind, testfit_u32(sizeof name + len));
    ev_bytes tail = {.bytes = (const unsigned char *)text, .len = testfit_u32(len)};
    memcpy(&name.text_bytes, &len, sizeof name.text_bytes);
    any_event(name.event_id);
    if (is_slug) posting_content_book_on_eslug(&story_state, &head, &name, tail);
    else posting_content_book_on_ename(&story_state, &head, &name, tail);
}

static void step_name(void) {
    static const char *const names[3] = {"", "First night", "Second night"};
    put_event_text(false, names[story_kit_below(3)]);
}

static void step_slug(void) {
    static const char *const slugs[3] = {"", "first-night", "second-night"};
    put_event_text(true, slugs[story_kit_below(3)]);
}

static void send_pictures(bool is_event, const ev_head *head, const pictures_kit_list *list) {
    if (is_event) {
        calendar_event_images_set event;
        ev_bytes tail = {.bytes = list->bytes + sizeof event, .len = testfit_u32(list->len - sizeof event)};
        memcpy(&event, list->bytes, sizeof event);
        posting_content_book_on_eimg(&story_state, head, &event, tail);
    } else {
        editorial_post_images_set event;
        ev_bytes tail = {.bytes = list->bytes + sizeof event, .len = testfit_u32(list->len - sizeof event)};
        memcpy(&event, list->bytes, sizeof event);
        posting_content_book_on_pics(&story_state, head, &event, tail);
    }
}

static void put_pictures(bool is_event, uint32_t number, bool has_event) {
    static const char *const addresses[2] = {"https://media.example.test/a.webp", "https://media.example.test/b.webp"};
    static pictures_kit_list list;
    uint8_t event_id[CALENDAR_ID_BYTES];
    const uint16_t kind = is_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET;
    ev_head head;
    pictures_kit_id(event_id, testfit_u8(number + 1u), has_event);
    pictures_kit_start(&list, event_id);
    pictures_kit_add(&list, "square", addresses[story_kit_below(2)]);
    head = story_head(kind, list.len);
    send_pictures(is_event, &head, &list);
}

static void step_event_pictures(void) {
    put_pictures(true, story_kit_below(STORY_KIT_POSTS), true);
}

static void step_post_pictures(void) {
    put_pictures(false, 8u * story_kit_below(STORY_KIT_POSTS / 8), false);
}

static void step_remove(void) {
    calendar_drop_event event = {0};
    ev_head head;
    any_event(event.event_id);
    head = story_head(POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, sizeof event);
    posting_content_book_on_edrop(&story_state, &head, &event);
}

static uint8_t any_rule(void) {
    return testfit_u8(1u + story_kit_below(STORY_RULES));
}

static void step_rule(void) {
    const editorial_route_set rule = {.route_id = any_rule(), .channel = any_channel(), .brand = testfit_u8(1u + story_kit_below(2)),
                                      .kind_mask = testfit_u8(1u + story_kit_below(3)), .enabled = story_kit_below(5) != 0 ? 1u : 0u,
                                      .lang = {'e', 'n'}, .flags = story_kit_below(2) != 0 ? EDITORIAL_ROUTE_REQUIRE_NAMED : 0u};
    ev_head head = story_head(EDITORIAL_ROUTE_SET, sizeof rule);
    posting_content_book_on_rset(&story_state, &head, &rule);
}

static void step_place(void) {
    static const char *const bases[3] = {"https://one.example.test/", "https://two.example.test/", "https://three.example.test/"};
    const char *base = bases[story_kit_below(3)];
    editorial_route_ids_set ids = {.route_id = story_kit_below(3) == 0 ? 0 : any_rule(), .channel = any_channel(), .id_count = 1,
                                   .kinds = {EDITORIAL_ROUTE_ID_OTHER}};
    const size_t len = strlen(base);
    ev_head head = story_head(EDITORIAL_ROUTE_IDS_SET, testfit_u32(sizeof ids + len));
    ev_bytes tail = {.bytes = (const unsigned char *)base, .len = testfit_u32(len)};
    memcpy(&ids.len_0, &len, sizeof ids.len_0);
    posting_content_book_on_rids(&story_state, &head, &ids, tail);
}

static void step_channel(void) {
    static const char name[] = "chan";
    editorial_channel_desc desc = {.channel = any_channel(), .mode = EDITORIAL_MODE_API, .enabled = 1, .lang_count = 1, .name_bytes = 4,
                                   .image_max = 4, .flags = EDITORIAL_CHAN_CAN_EDIT};
    ev_head head = story_head(EDITORIAL_CHANNEL_DESC, testfit_u32(sizeof desc + 4u));
    ev_bytes tail = {.bytes = (const unsigned char *)name, .len = 4u};
    desc.service = story_kit_below(2) != 0 ? POSTING_CONTENT_SERVICE_WITH_EVENT : 1;
    if (story_kit_below(2) != 0) desc.flags |= EDITORIAL_CHAN_CAN_DELETE;
    posting_content_book_on_cdesc(&story_state, &head, &desc, tail);
}

static void step_other(void) {
    const clock_tick tick = {0};
    const editorial_channel_account account = {.channel = any_channel(),
                                               .account = story_kit_below(2) != 0 ? EDITORIAL_ACCOUNT_TEST : EDITORIAL_ACCOUNT_LIVE};
    if (story_kit_below(2) != 0) {
        ev_head head = story_head(EDITORIAL_CHANNEL_ACCOUNT, sizeof account);
        posting_content_book_on_account(&story_state, &head, &account);
    } else {
        ev_head head = story_head(EDITORIAL_CLOCK_TICK, sizeof tick);
        posting_content_book_on_tick(&story_state, &head, &tick);
    }
}

static void put_due(uint32_t number, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    editorial_pub_due due = {.due_utc = story_kit_below(3) == 0 ? 0 : story_kit_now_utc(), .revision = story_revisions[number], .channel = channel,
                             .mode = EDITORIAL_MODE_API};
    ev_head head = story_head(EDITORIAL_PUB_DUE, sizeof due);
    memcpy(due.pub_id, pub_id, sizeof due.pub_id);
    story_kit_post_id(number, due.post_id);
    posting_content_book_on_pdue(&story_state, &head, &due);
}

static void put_call(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    static const uint8_t operations[3] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    static const uint8_t results[4] = {CHANNELS_RESULT_LIVE, CHANNELS_RESULT_UNKNOWN, CHANNELS_RESULT_CONTENT_REFUSED, CHANNELS_RESULT_RATE_LIMITED};
    channels_started started = {.channel = channel, .operation = operations[story_kit_below(3)], .call = 1, .attempt = 1};
    channels_ended ended = {.channel = channel, .operation = started.operation, .result = results[story_kit_below(4)], .call = 1};
    ev_head head = story_head(CHANNELS_STARTED, sizeof started);
    memcpy(started.pub_id, pub_id, sizeof started.pub_id);
    memcpy(ended.pub_id, pub_id, sizeof ended.pub_id);
    posting_content_book_on_started(&story_state, &head, &started);
    if (story_kit_below(4) != 0) {
        ev_head end_head = story_head(CHANNELS_ENDED, sizeof ended);
        posting_content_book_on_ended(&story_state, &end_head, &ended);
    }
}

static void put_end(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    editorial_pub_live live = {.channel = channel, .confirmed = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    editorial_pub_failed failed = {.channel = channel, .actor = story_kit_below(2) != 0 ? EDITORIAL_PUB_ACTOR_PERSON : EDITORIAL_PUB_ACTOR_SYSTEM};
    ev_bytes tail = {0};
    memcpy(live.pub_id, pub_id, sizeof live.pub_id);
    memcpy(failed.pub_id, pub_id, sizeof failed.pub_id);
    if (story_kit_below(3) != 0) {
        ev_head head = story_head(EDITORIAL_PUB_LIVE, sizeof live);
        posting_content_book_on_plive(&story_state, &head, &live, tail);
    } else {
        ev_head head = story_head(EDITORIAL_PUB_FAILED, sizeof failed);
        posting_content_book_on_pfail(&story_state, &head, &failed, tail);
    }
}

static void step_message(void) {
    const uint32_t number = story_kit_below(STORY_KIT_POSTS);
    const uint8_t channel = testfit_u8(1u + number % STORY_KIT_CHANNELS);
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    if (story_revisions[number] == 0) return;
    story_kit_post_id(number, pub_id);
    pub_id[0] = 0x50;
    pub_id[1] = testfit_u8(story_revisions[number]);
    if (story_kit_below(2) != 0) put_due(number, pub_id, channel);
    if (story_kit_below(2) != 0) put_call(pub_id, channel);
    if (story_kit_below(2) != 0) put_end(pub_id, channel);
}

static void step_drop(void) {
    const uint32_t number = story_kit_below(STORY_KIT_POSTS);
    editorial_post_stale stale = {.revision = story_revisions[number], .reason = EDITORIAL_STALE_EVENT_CHANGED};
    editorial_post_rejected rejected = {.revision = story_revisions[number], .person = 1};
    ev_bytes tail = {0};
    if (story_revisions[number] == 0) return;
    story_kit_post_id(number, stale.post_id);
    story_kit_post_id(number, rejected.post_id);
    if (story_kit_below(2) != 0) {
        ev_head head = story_head(EDITORIAL_POST_STALE, sizeof stale);
        posting_content_book_on_stale(&story_state, &head, &stale);
    } else {
        ev_head head = story_head(EDITORIAL_POST_REJECTED, sizeof rejected);
        posting_content_book_on_rej(&story_state, &head, &rejected, tail);
    }
}

typedef void story_step(void);

static story_step *const STORY_STEPS[STORY_KIT_STEPS] = {
    [STORY_KIT_TEXT] = step_text, [STORY_KIT_APPROVE] = step_approve, [STORY_KIT_EVENT] = step_event,
    [STORY_KIT_NAME] = step_name, [STORY_KIT_SLUG] = step_slug, [STORY_KIT_EVENT_PICTURES] = step_event_pictures,
    [STORY_KIT_REMOVE] = step_remove, [STORY_KIT_RULE] = step_rule, [STORY_KIT_PLACE] = step_place,
    [STORY_KIT_CHANNEL] = step_channel, [STORY_KIT_POST_PICTURES] = step_post_pictures, [STORY_KIT_OTHER] = step_other, [STORY_KIT_MESSAGE] = step_message,
    [STORY_KIT_DROP] = step_drop};

void story_kit_open(uint64_t seed) {
    memset(&story_state, 0, sizeof story_state);
    memset(story_revisions, 0, sizeof story_revisions);
    simrng_seed(&story_random, seed);
    story_seq = 0;
}

story_kit_step story_kit_next(void) {
    static const uint8_t mix[24] = {STORY_KIT_TEXT, STORY_KIT_TEXT, STORY_KIT_TEXT, STORY_KIT_APPROVE, STORY_KIT_APPROVE,
                                    STORY_KIT_APPROVE, STORY_KIT_APPROVE, STORY_KIT_APPROVE, STORY_KIT_EVENT, STORY_KIT_EVENT,
                                    STORY_KIT_NAME, STORY_KIT_SLUG, STORY_KIT_SLUG, STORY_KIT_EVENT_PICTURES, STORY_KIT_REMOVE,
                                    STORY_KIT_RULE, STORY_KIT_PLACE, STORY_KIT_CHANNEL, STORY_KIT_POST_PICTURES, STORY_KIT_OTHER,
                                    STORY_KIT_MESSAGE, STORY_KIT_MESSAGE, STORY_KIT_MESSAGE, STORY_KIT_DROP};
    const story_kit_step step = mix[story_kit_below(sizeof mix)];
    STORY_STEPS[step]();
    return step;
}
