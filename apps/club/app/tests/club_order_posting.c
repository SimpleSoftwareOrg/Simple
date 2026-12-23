#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"

enum { CLUB_ORDER_PERSON = 1, CLUB_ORDER_EVENT_ROOM = 4096, CLUB_ORDER_ARGS = 512 };

static _Alignas(8) unsigned char club_order_setup_room[CLUB_ORDER_EVENT_ROOM];
static char club_order_args[CLUB_ORDER_ARGS];

static bool club_order_channel(void) {
    editorial_channel_set chset = {.channel = 1u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 4u};
    editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 1024u, .image_max_bytes = 5242880u,
        .sched_min_s = 0u, .sched_max_s = 86400u, .media_formats = EDITORIAL_MEDIA_JPEG,
        .image_max = 1u, .channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u,
        .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
        .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(club_order_setup_room, &chset, sizeof chset);
    memcpy(club_order_setup_room + sizeof chset, "chan", 4u);
    if (!club_order_push(CLUB_POSTING, EDITORIAL_CHANNEL_SET, club_order_setup_room, sizeof chset + 4u)) return false;
    memcpy(club_order_setup_room, &desc, sizeof desc);
    memcpy(club_order_setup_room + sizeof desc, "chan", 4u);
    return club_order_push(CLUB_POSTING, EDITORIAL_CHANNEL_DESC, club_order_setup_room, sizeof desc + 4u);
}

static bool club_order_route(void) {
    editorial_route_set route = {.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                 .lang = {'e', 'n'}};
    editorial_route_ids_set ids = {.channel = 1u, .id_count = 1u, .kinds = {1u}, .len_0 = 14u};
    if (!club_order_push(CLUB_POSTING, EDITORIAL_ROUTE_SET, &route, sizeof route)) return false;
    memcpy(club_order_setup_room, &ids, sizeof ids);
    memcpy(club_order_setup_room + sizeof ids, "-1009998887776", 14u);
    return club_order_push(CLUB_POSTING, EDITORIAL_ROUTE_IDS_SET, club_order_setup_room, sizeof ids + 14u);
}

bool club_order_switch(bool switch_on) {
    channels_switch_set toggle = {.person = CLUB_ORDER_PERSON, .channel = 1u, .enabled = switch_on ? 1u : 0u};
    return club_order_push(CLUB_POSTING, CHANNELS_SWITCH_SET, &toggle, sizeof toggle);
}

bool club_order_setup(bool switch_on) {
    editorial_posting_editor_set editor = {.person = CLUB_ORDER_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = CLUB_ORDER_PERSON, .enabled = 1u};
    if (!club_order_channel() || !club_order_route()) return false;
    if (!club_order_push(CLUB_POSTING, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor)) return false;
    if (!club_order_push(CLUB_POSTING, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver)) return false;
    return !switch_on || club_order_switch(true);
}

static const posts_entry *club_order_post(uint32_t number) {
    uint32_t bytes = 0;
    const posts_state *posts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posts", &bytes);
    uint8_t event_id[16];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    club_order_id(event_id, number);
    if (posts == NULL || !drafting_post_id(event_id, 1, "en", post_id)) return NULL;
    return posts_find(posts, post_id);
}

bool club_order_approvable(uint32_t number) {
    const posts_entry *entry = club_order_post(number);
    if (entry == NULL) return false;
    return entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_APPROVED_STATE ||
           entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static void club_order_hex(const uint8_t *bytes, uint32_t len, char *target) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < len; index++) {
        target[index * 2u] = digits[(bytes[index] >> 4) & 0x0Fu];
        target[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    target[len * 2u] = '\0';
}

static bool club_order_approve(uint32_t number) {
    const posts_entry *entry = club_order_post(number);
    char post[EDITORIAL_ID_BYTES * 2 + 1];
    char hash[65];
    if (entry == NULL || entry->state != EDITORIAL_POST_DRAFT) return false;
    club_order_hex(entry->post_id, EDITORIAL_ID_BYTES, post);
    (void)snprintf(club_order_args, sizeof club_order_args, "\"action\":\"show\",\"post_id\":\"%s\"", post);
    if (!club_order_tool("posting", club_order_args) || !club_order_answer_hex("content_hash: ", hash, 64)) return false;
    (void)snprintf(club_order_args, sizeof club_order_args,
                   "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post, hash);
    if (!club_order_tool("posting", club_order_args)) return false;
    (void)snprintf(club_order_args, sizeof club_order_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post, (long long)(club_order_wall() + CLUB_ORDER_HOUR_S));
    return club_order_tool("posting", club_order_args);
}

uint32_t club_order_approve_all(void) {
    uint32_t approved = 0;
    for (uint32_t number = 1; number <= CLUB_ORDER_EVENTS; number++) {
        if (club_order_approve(number)) approved++;
    }
    return approved;
}
