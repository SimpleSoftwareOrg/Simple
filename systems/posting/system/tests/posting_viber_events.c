#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_viber_app.h"
#include "systems/posting/system/tests/posting_viber_events.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    POSTING_VIBER_EVENT_BUF_BYTES = 4096,
    POSTING_VIBER_EVENT_TOKEN_MAX = 128,
    POSTING_VIBER_EVENT_CHUNK = 4096
};

static _Alignas(8) unsigned char event_buf[POSTING_VIBER_EVENT_BUF_BYTES];
static char event_url[POSTING_VIBER_EVENT_URL_MAX];
static char event_images[EDITORIAL_IMAGES_BYTES];
static core_str_t event_urls[EDITORIAL_IMAGES_MAX];
static unsigned char event_chunk[POSTING_VIBER_EVENT_CHUNK + POSTING_VIBER_EVENT_TOKEN_MAX];

static uint8_t event_u8(size_t value) {
    uint8_t result = 0;
    size_t capped = value <= UINT8_MAX ? value : UINT8_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

static uint16_t event_u16(size_t value) {
    uint16_t result = 0;
    size_t capped = value <= UINT16_MAX ? value : UINT16_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

static uint32_t event_u32(size_t value) {
    uint32_t result = 0;
    size_t capped = value <= UINT32_MAX ? value : UINT32_MAX;
    memcpy(&result, &capped, sizeof result);
    return result;
}

static void event_id_of(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[15] = event_u8(number & 0xFFu);
}

static bool event_setup_channel(void) {
    editorial_channel_set set = {.channel = 2u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 5u};
    editorial_channel_desc desc = {
        .text_max_chars = 768u, .caption_max_chars = 768u, .image_max_bytes = 1048576u,
        .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 1u, .channel = 2u, .mode = 1u,
        .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .service = 2u, .enabled = 1u,
        .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 5u
    };
    static const char name[] = "viber";
    memcpy(event_buf, &set, sizeof set);
    memcpy(event_buf + sizeof set, name, sizeof name - 1u);
    if (!posting_viber_app_push(EDITORIAL_CHANNEL_SET, event_buf, event_u32(sizeof set + 5u))) return false;
    memcpy(event_buf, &desc, sizeof desc);
    memcpy(event_buf + sizeof desc, name, sizeof name - 1u);
    return posting_viber_app_push(EDITORIAL_CHANNEL_DESC, event_buf, event_u32(sizeof desc + 5u));
}

static bool event_setup_route(void) {
    editorial_route_set route = {.route_id = 1u, .channel = 2u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                 .lang = {'e', 'n'}};
    return posting_viber_app_push(EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static bool event_setup_ids(void) {
    editorial_route_ids_set ids;
    static const char member[] = "viber-member-01";
    memset(&ids, 0, sizeof ids);
    ids.channel = 2u;
    ids.id_count = 1u;
    ids.kinds[0] = EDITORIAL_ROUTE_ID_MEMBER;
    ids.len_0 = event_u8(sizeof member - 1u);
    memcpy(event_buf, &ids, sizeof ids);
    memcpy(event_buf + sizeof ids, member, sizeof member - 1u);
    return posting_viber_app_push(EDITORIAL_ROUTE_IDS_SET, event_buf,
                                  event_u32(sizeof ids + sizeof member - 1u));
}

static bool event_setup_base(void) {
    editorial_image_base_set base = {.base_bytes = 27u};
    static const char base_url[] = "https://media.example.test/";
    memcpy(event_buf, &base, sizeof base);
    memcpy(event_buf + sizeof base, base_url, 27u);
    return posting_viber_app_push(EDITORIAL_IMAGE_BASE_SET, event_buf, event_u32(sizeof base + 27u));
}

bool posting_viber_events_setup(void) {
    channels_switch_set toggle = {.person = 9u, .channel = 2u, .enabled = 1u};
    if (!event_setup_channel()) return false;
    if (!event_setup_route()) return false;
    if (!event_setup_ids()) return false;
    if (!event_setup_base()) return false;
    return posting_viber_app_push(CHANNELS_SWITCH_SET, &toggle, sizeof toggle);
}

bool posting_viber_events_seed_image(uint32_t number, const char *variant, const char *url) {
    calendar_event_images_set head;
    calendar_image_row row;
    size_t variant_len = strlen(variant);
    size_t url_len = strlen(url);
    if (variant_len > CALENDAR_IMAGE_VARIANT_MAX || url_len > CALENDAR_IMAGE_URL_MAX) return false;
    memset(&head, 0, sizeof head);
    event_id_of(head.event_id, 0x20u, number);
    head.count = 1u;
    memset(&row, 0, sizeof row);
    row.order = 0u;
    row.var_len = event_u8(variant_len);
    row.url_len = event_u16(url_len);
    memcpy(row.variant, variant, variant_len);
    memcpy(row.url, url, url_len);
    memcpy(event_buf, &head, sizeof head);
    memcpy(event_buf + sizeof head, &row, sizeof row);
    return posting_viber_app_push_venue(CALENDAR_EVENT_IMAGES_SET, event_buf, event_u32(sizeof head + sizeof row));
}

static bool event_hold(uint32_t number) {
    calendar_event_set event = {.start_utc = POSTING_VIBER_EVENT_START_UTC + 7200,
                                .end_utc = POSTING_VIBER_EVENT_START_UTC + 14400, .brand = 8u, .status = 1u};
    event_id_of(event.event_id, 0x20u, number);
    return posting_viber_app_push_venue(CALENDAR_EVENT_SET, &event, sizeof event);
}

static bool event_draft_fill(editorial_draft_wanted *draft, uint32_t number, const char *text) {
    size_t text_len = strlen(text);
    if (text_len > EDITORIAL_TEXT_MAX) return false;
    memset(draft, 0, sizeof *draft);
    event_id_of(draft->post_id, 0x10u, number);
    event_id_of(draft->event_id, 0x20u, number);
    draft->event_start_utc = POSTING_VIBER_EVENT_START_UTC + 7200;
    draft->revision = 1u;
    draft->text_bytes = event_u16(text_len);
    draft->channel = 2u;
    draft->brand = 1u;
    draft->lang[0] = 'e';
    draft->lang[1] = 'n';
    draft->origin = 1u;
    draft->actor = 1u;
    return true;
}

static bool event_draft_variant(editorial_draft_wanted *draft, const char *variant) {
    size_t variant_len;
    if (variant == NULL) return true;
    variant_len = strlen(variant);
    if (variant_len > EDITORIAL_IMAGE_NAME_BYTES) return false;
    draft->image_count = 1u;
    memset(draft->images, 0, sizeof draft->images);
    memcpy(draft->images, variant, variant_len);
    return true;
}

bool posting_viber_events_draft(uint32_t number, const char *text, const char *variant) {
    editorial_draft_wanted draft;
    size_t text_len = strlen(text);
    if (!event_hold(number)) return false;
    if (!event_draft_fill(&draft, number, text) || !event_draft_variant(&draft, variant)) return false;
    memcpy(event_buf, &draft, sizeof draft);
    memcpy(event_buf + sizeof draft, text, text_len);
    return posting_viber_app_push(EDITORIAL_DRAFT_WANTED, event_buf, event_u32(sizeof draft + text_len));
}

static bool event_hash_images(posts_content_ref *ref, const char *variant, const char *url) {
    size_t variant_len = variant != NULL ? strlen(variant) : 0u;
    size_t url_len = url != NULL ? strlen(url) : 0u;
    if (variant == NULL || url == NULL) return true;
    if (variant_len > EDITORIAL_IMAGE_NAME_BYTES || url_len > sizeof event_url) return false;
    memset(event_images, 0, sizeof event_images);
    memcpy(event_images, variant, variant_len);
    memcpy(event_url, url, url_len);
    event_urls[0] = (core_str_t){event_url, url_len};
    ref->image_count = 1u;
    ref->images = event_images;
    ref->image_urls = event_urls;
    return true;
}

static bool event_content_hash(const char *text, const char *variant, const char *url,
                               uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    posts_content_ref ref;
    uint8_t content[EDITORIAL_HASH_BYTES];
    posting_approval_facts facts = {.content = content, .start_utc = POSTING_VIBER_EVENT_START_UTC + 7200, .has_event = 1u};
    size_t text_len = strlen(text);
    if (text_len > UINT16_MAX) return false;
    memset(&ref, 0, sizeof ref);
    ref.text = text;
    ref.text_bytes = event_u16(text_len);
    ref.lang[0] = 'e';
    ref.lang[1] = 'n';
    if (!event_hash_images(&ref, variant, url) || !posts_content_hash(&ref, content)) return false;
    return posting_approval_hash(&facts, out_hash);
}

bool posting_viber_events_approve(uint32_t number, const char *text, const char *variant, const char *url) {
    editorial_approve_wanted approve;
    memset(&approve, 0, sizeof approve);
    event_id_of(approve.post_id, 0x10u, number);
    approve.revision = 1u;
    approve.person = 9u;
    approve.actor = 2u;
    if (!event_content_hash(text, variant, url, approve.content_hash)) return false;
    return posting_viber_app_push(EDITORIAL_APPROVE_WANTED, &approve, sizeof approve);
}

bool posting_viber_events_schedule(uint32_t number, int64_t due_utc) {
    editorial_schedule_wanted schedule;
    memset(&schedule, 0, sizeof schedule);
    event_id_of(schedule.post_id, 0x10u, number);
    schedule.due_utc = due_utc;
    schedule.revision = 1u;
    schedule.channel = 2u;
    schedule.actor = 1u;
    return posting_viber_app_push(EDITORIAL_SCHEDULE_WANTED, &schedule, sizeof schedule);
}

bool posting_viber_events_publish_text(uint32_t number, const char *text, int64_t due_utc) {
    if (!posting_viber_events_draft(number, text, NULL)) return false;
    if (!posting_viber_events_approve(number, text, NULL, NULL)) return false;
    return posting_viber_events_schedule(number, due_utc);
}

bool posting_viber_events_publish_picture(uint32_t number, const char *text, const char *url, int64_t due_utc) {
    if (!posting_viber_events_seed_image(number, "poster", url)) return false;
    if (!posting_viber_events_draft(number, text, "poster")) return false;
    if (!posting_viber_events_approve(number, text, "poster", url)) return false;
    return posting_viber_events_schedule(number, due_utc);
}

static bool event_contains(const unsigned char *haystack, size_t haystack_len, const char *needle,
                           size_t needle_len) {
    if (needle_len == 0u || needle_len > haystack_len) return false;
    for (size_t index = 0u; index + needle_len <= haystack_len; index++) {
        if (memcmp(haystack + index, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool event_log_read(ports_kfs_t files, uint64_t offset, size_t carry, size_t *out_got) {
    *out_got = 0u;
    if (files.ops->read_at(files.ctx, core_str_from_cstr("events.raw"), offset, event_chunk + carry,
                           POSTING_VIBER_EVENT_CHUNK, out_got) != PORTS_KFS_OK) return false;
    return true;
}

static size_t event_log_keep(size_t token_len, size_t carry, size_t got) {
    size_t keep = token_len > 1u ? token_len - 1u : 0u;
    if (keep > carry + got) keep = carry + got;
    memmove(event_chunk, event_chunk + carry + got - keep, keep);
    return keep;
}

bool posting_viber_events_token_in_log(void) {
    hostsim *sim = posting_viber_app_host();
    ports_kfs_t files = hostsim_files(sim, HOSTSIM_PLACE_DATA);
    const char *token = posting_viber_app_token();
    size_t token_len = strlen(token);
    size_t carry = 0u;
    uint64_t offset = 0u;
    if (token_len > POSTING_VIBER_EVENT_TOKEN_MAX) return true;
    for (;;) {
        size_t got = 0u;
        if (!event_log_read(files, offset, carry, &got)) return true;
        if (event_contains(event_chunk, carry + got, token, token_len)) return true;
        if (got < POSTING_VIBER_EVENT_CHUNK) return false;
        offset += got;
        carry = event_log_keep(token_len, carry, got);
    }
}

bool posting_viber_events_token_in_states(void) {
    hostsim *sim = posting_viber_app_host();
    const evhost *host = &sim->memory.host;
    const evplan *plan = &host->plan;
    const char *token = posting_viber_app_token();
    size_t token_len = strlen(token);
    for (uint16_t system = 0u; system < plan->system_count; system++) {
        for (uint16_t selector = 0u; selector < plan->systems[system].selector_count; selector++) {
            uint32_t bytes = 0u;
            const unsigned char *state = evhost_state(host, system, selector, &bytes);
            if (state != NULL && event_contains(state, bytes, token, token_len)) return true;
        }
    }
    return false;
}

typedef struct event_count {
    uint16_t kind;
    uint32_t count;
} event_count;

static bool event_count_visit(void *context, const rawfile_record *record) {
    event_count *count = context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system != POSTING_VIBER_APP_POSTING + 1u) return true;
    if (record->head.kind == count->kind) count->count++;
    return true;
}

uint32_t posting_viber_events_count_kind(uint16_t kind) {
    event_count count = {.kind = kind, .count = 0u};
    if (hostsim_records(posting_viber_app_host(), event_count_visit, &count) != RAWFILE_OK) return UINT32_MAX;
    return count.count;
}
