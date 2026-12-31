#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/venue/club_venue.h"
#include "lib/base/core/buf.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/shared/money_venue/money_venue.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/outside/viva/viva_parse/viva_parse.h"
#include "systems/outside/viva/viva_sync/viva_sync.h"

static const char account_host[] = "accounts.vivapayments.com";
static const char account_client[] = "VIVA_ACCOUNT_CLIENT_ID";
static const char account_secret[] = "VIVA_ACCOUNT_CLIENT_SECRET";

static core_str_t value_of(const root_setting_job *job, uint32_t key) {
    return secrets_local(job->store, core_str_from_cstr(club_venue_key_name(key)));
}

static uint8_t refused(root_setting_job *job, club_venue_refusal refusal) {
    core_buf_t line;
    if (job->problem == NULL || !core_buf_init(&line, job->problem, job->problem_bytes)) return ROOT_SETTING_REFUSED;
    core_buf_put_str(&line, core_str_from_cstr(club_venue_key_name(refusal.key)));
    core_buf_put_char(&line, ' ');
    core_buf_put_str(&line, core_str_from_cstr(club_venue_rule_text(refusal.rule)));
    return ROOT_SETTING_REFUSED;
}

static uint8_t told(root_setting_job *job, uint32_t length, bool same) {
    job->length = length;
    if (job->state == NULL) return ROOT_SETTING_POST;
    return same ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
}

static uint8_t posted(root_setting_job *job, const void *payload, uint32_t length, bool same) {
    if (length > job->capacity || job->payload == NULL) return ROOT_SETTING_REFUSED;
    memcpy(job->payload, payload, length);
    return told(job, length, same);
}

__attribute__((noinline)) static bool holds_tills(const root_setting_job *job, const icash_tills_set *tills) {
    icash_parse_receipts_tills mapped;
    if (job->state == NULL) return false;
    icash_parse_receipts_tills_from(tills, &mapped);
    return memcmp(&mapped, job->state, sizeof mapped) == 0;
}

static uint8_t make_tills(root_setting_job *job) {
    icash_tills_set tills;
    core_str_t values[CLUB_VENUE_ICASH_KEYS];
    club_venue_refusal refusal;
    for (uint32_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) values[key] = value_of(job, VENUE_KEY_DOOR + key);
    refusal = club_venue_tills(values, &tills);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    return posted(job, &tills, sizeof tills, holds_tills(job, &tills));
}

static uint8_t make_config(root_setting_job *job) {
    viva_config_set config;
    viva_parse_config mapped;
    club_venue_refusal refusal = club_venue_viva(value_of(job, VENUE_KEY_TERMINALS), value_of(job, VENUE_KEY_SALES_FROM), &config);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    viva_parse_config_from(&config, &mapped);
    return posted(job, &config, sizeof config, job->state != NULL && memcmp(&mapped, job->state, sizeof mapped) == 0);
}

_Static_assert(_Alignof(club_venue_brands) == 1 && sizeof(club_venue_brands) <= ROOT_SETTING_BYTES, "the brands are written where the event goes");
_Static_assert(sizeof(((club_venue_brands *)0)->rows) == sizeof(((d1_parse_brands *)0)->brand), "the state holds the rows as the event has them");

static bool holds_brands(const root_setting_job *job, const club_venue_brands *brands) {
    const d1_parse_brands *held = job->state;
    return held != NULL && held->count == brands->fixed.count && memcmp(held->brand, brands->rows, sizeof held->brand) == 0;
}

static uint8_t make_brands(root_setting_job *job) {
    void *room = job->payload;
    club_venue_brands *brands = room;
    core_str_t values[CLUB_VENUE_BRAND_KEYS];
    club_venue_refusal refusal;
    uint32_t row_bytes = D1_BRAND_ROW_BYTES;
    if (brands == NULL || job->capacity < sizeof *brands) return ROOT_SETTING_REFUSED;
    for (uint32_t slot = 0; slot < CLUB_VENUE_BRAND_KEYS; slot++) values[slot] = value_of(job, VENUE_KEY_BRAND_FIRST + slot);
    refusal = club_venue_brands_parse(values, brands);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    return told(job, D1_BRANDS_SET_BYTES + brands->fixed.count * row_bytes, holds_brands(job, brands));
}

static uint8_t make_hold(root_setting_job *job) {
    signin_hold hold = {.slots = CLUB_HOLD_SLOTS};
    const signin_pace *pace = job->state;
    return posted(job, &hold, sizeof hold, pace != NULL && pace->hold_slots == hold.slots);
}

static bool account_given(const secrets *store) {
    core_str_t host = core_str_from_cstr(account_host);
    core_str_t client = secrets_for_host(store, core_str_from_cstr(account_client), host);
    core_str_t secret = secrets_for_host(store, core_str_from_cstr(account_secret), host);
    return client.len > 0 && secret.len > 0;
}

static uint8_t make_account(root_setting_job *job) {
    viva_account_set account;
    const viva_sync_sync *sync = job->state;
    memset(&account, 0, sizeof account);
    account.keys = account_given(job->store) ? 1u : 0u;
    return posted(job, &account, sizeof account, sync != NULL && sync->account_keys == account.keys);
}

enum { OWNER_EMAIL_THIRD = 2, OWNER_EMAIL_FOURTH = 3 };

static uint32_t owners_event(const people_owners *owners, unsigned char *event) {
    people_owners_seeded fixed = {.count = owners->count, .email_1_bytes = owners->email_bytes[0],
                                  .email_2_bytes = owners->email_bytes[1], .email_3_bytes = owners->email_bytes[OWNER_EMAIL_THIRD],
                                  .email_4_bytes = owners->email_bytes[OWNER_EMAIL_FOURTH]};
    uint32_t used = PEOPLE_OWNERS_SEEDED_BYTES;
    memcpy(event, &fixed, sizeof fixed);
    for (uint32_t index = 0; index < owners->count && index < PEOPLE_OWNERS_MAX; index++) {
        memcpy(event + used, owners->email[index], owners->email_bytes[index]);
        used += owners->email_bytes[index];
    }
    return used;
}

__attribute__((noinline)) static uint8_t posted_owners(root_setting_job *job, const people_owners *owners) {
    unsigned char event[PEOPLE_OWNERS_SEEDED_BYTES + PEOPLE_OWNERS_TAIL_MAX];
    return posted(job, event, owners_event(owners, event), job->state != NULL && memcmp(owners, job->state, sizeof *owners) == 0);
}

static uint8_t make_owners(root_setting_job *job) {
    people_owners owners;
    club_venue_refusal refusal = club_venue_owners(value_of(job, VENUE_KEY_OWNERS), &owners);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    return posted_owners(job, &owners);
}

_Static_assert(MONEY_OWNERS_MAX == PEOPLE_OWNERS_MAX && MONEY_OWNER_EMAIL_MAX == PEOPLE_EMAIL_MAX &&
                   MONEY_OWNER_EMAIL_MIN == PEOPLE_OWNER_EMAIL_MIN,
               "Money takes the list Venue takes");

static uint32_t money_owners_event(const people_owners *owners, unsigned char *event) {
    money_owners_set fixed = {.count = owners->count, .email_1_bytes = owners->email_bytes[0],
                              .email_2_bytes = owners->email_bytes[1], .email_3_bytes = owners->email_bytes[OWNER_EMAIL_THIRD],
                              .email_4_bytes = owners->email_bytes[OWNER_EMAIL_FOURTH]};
    uint32_t used = MONEY_OWNERS_SET_BYTES;
    memcpy(event, &fixed, sizeof fixed);
    for (uint32_t index = 0; index < owners->count && index < MONEY_OWNERS_MAX; index++) {
        memcpy(event + used, owners->email[index], owners->email_bytes[index]);
        used += owners->email_bytes[index];
    }
    return used;
}

static bool money_holds(const money_venue_venue *venue, const people_owners *owners) {
    const money_venue_owners *held = &venue->owners;
    return held->count == owners->count && memcmp(held->length, owners->email_bytes, sizeof held->length) == 0 &&
           memcmp(held->email, owners->email, sizeof held->email) == 0;
}

__attribute__((noinline)) static uint8_t posted_money_owners(root_setting_job *job, const people_owners *owners) {
    unsigned char event[MONEY_OWNERS_SET_BYTES + MONEY_OWNERS_TAIL_MAX];
    return posted(job, event, money_owners_event(owners, event), job->state != NULL && money_holds(job->state, owners));
}

static uint8_t make_money_owners(root_setting_job *job) {
    people_owners owners;
    club_venue_refusal refusal = club_venue_owners(value_of(job, VENUE_KEY_OWNERS), &owners);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    return posted_money_owners(job, &owners);
}

__attribute__((noinline)) static bool holds_image_base(const root_setting_job *job, const club_venue_image *image) {
    d1_content_base mapped;
    if (job->state == NULL) return false;
    d1_parse_image_base_from(&image->fixed, (ev_bytes){.bytes = (const unsigned char *)image->url, .len = image->fixed.url_len}, &mapped);
    return memcmp(&mapped, job->state, sizeof mapped) == 0;
}

static uint8_t make_image_base(root_setting_job *job) {
    club_venue_image image;
    club_venue_refusal refusal = club_venue_image_base(value_of(job, VENUE_KEY_IMAGE_BASE), &image);
    if (refusal.rule != VENUE_OK) return refused(job, refusal);
    return posted(job, &image, (uint32_t)D1_IMAGE_BASE_SET_BYTES + image.fixed.url_len, holds_image_base(job, &image));
}

const root_setting club_settings[CLUB_SETTINGS] = {
    {.make = make_tills, .selector = "icash.tills", .state_bytes = sizeof(icash_parse_receipts_tills),
     .system = CLUB_OUTSIDE, .kind = ICASH_TILLS_SET},
    {.make = make_config, .selector = "viva.config", .state_bytes = sizeof(viva_parse_config),
     .system = CLUB_OUTSIDE, .kind = VIVA_CONFIG_SET},
    {.make = make_brands, .selector = "d1.brands", .state_bytes = sizeof(d1_parse_brands),
     .system = CLUB_OUTSIDE, .kind = D1_BRANDS_SET},
    {.make = make_hold, .selector = "signin.pace", .state_bytes = sizeof(signin_pace),
     .system = CLUB_FRONT, .kind = MCP_SIGNIN_HOLD},
    {.make = make_account, .selector = "viva.sync", .state_bytes = sizeof(viva_sync_sync),
     .system = CLUB_OUTSIDE, .kind = VIVA_ACCOUNT_SET},
    {.make = make_owners, .selector = "people.owners", .state_bytes = sizeof(people_owners),
     .system = CLUB_VENUE, .kind = PEOPLE_OWNERS_SEEDED},
    {.make = make_image_base, .selector = "d1.image_base", .state_bytes = sizeof(d1_content_base),
     .system = CLUB_OUTSIDE, .kind = D1_IMAGE_BASE_SET},
    {.make = make_money_owners, .selector = "money.venue", .state_bytes = sizeof(money_venue_venue),
     .system = CLUB_MONEY, .kind = MONEY_OWNERS_SET},
};
