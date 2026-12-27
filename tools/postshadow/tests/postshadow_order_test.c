#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "tools/postshadow/tests/postshadow_test_kit.h"

enum {
    ORDER_STATES = 300,
    ORDER_SHUFFLES = 5,
    ORDER_MAX_ITEMS = 6,
    ORDER_OUT_CAP = 8192
};

typedef struct postshadow_order_rec {
    int64_t published_utc;
    uint8_t channel;
    char lang[EDITORIAL_LANG_BYTES];
    char text[16];
} postshadow_order_rec;

static posts_state order_posts;
static schedule_state order_sched;
static postshadow_work order_work;
static postshadow_kit_lines order_base_out;
static postshadow_kit_lines order_next_out;
static postshadow_kit_lines order_err;
static uint8_t order_naive_used[ORDER_MAX_ITEMS];
static uint32_t order_perm[ORDER_MAX_ITEMS];
static unsigned char order_exp_buf[4096];

static uint64_t postshadow_order_rng(uint64_t *state) {
    uint64_t value = *state + 0x9e3779b97f4a7c15ULL;
    *state = value;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

static void postshadow_order_fill_posts(uint64_t *seed, uint32_t post_count) {
    memset(&order_posts, 0, sizeof order_posts);
    schedule_init(&order_sched);
    for (uint32_t slot = 0; slot < post_count; slot++) {
        posts_entry *entry = &order_posts.entries[slot];
        uint64_t pick = postshadow_order_rng(seed);
        bool has_due = (pick & 1u) != 0;
        int64_t week_offset = (int64_t)((pick >> 1) % 2u) * 7 * 86400;
        int64_t due_utc = 1799625600 + week_offset + (int64_t)((pick >> 2) % 6u) * 3600;
        entry->post_id[0] = 0x50u;
        entry->post_id[15] = (uint8_t)((pick >> 6) % 32u + 1u);
        entry->post_id[14] = (uint8_t)(slot + 1u);
        entry->event_id[15] = (uint8_t)(slot + 1u);
        posting_approval_mark_no_event(entry->event_id);
        entry->channel = (uint8_t)(1u + ((pick >> 12) % 2u));
        entry->lang[0] = ((pick >> 14) & 1u) == 0 ? 'e' : 'b';
        entry->lang[1] = entry->lang[0] == 'e' ? 'n' : 'g';
        entry->brand = 1u;
        entry->revision = 1u;
        entry->state = has_due ? EDITORIAL_POST_SCHEDULED_STATE : EDITORIAL_POST_DRAFT;
        entry->due_utc = has_due ? due_utc : 0;
        entry->text_bytes = (uint16_t)snprintf(order_posts.texts[slot], 16, "P%u", (unsigned)slot);
    }
}

static void postshadow_order_fill_recs(uint64_t *seed, postshadow_order_rec *recs, uint32_t rec_count) {
    for (uint32_t index = 0; index < rec_count; index++) {
        uint64_t pick = postshadow_order_rng(seed);
        int64_t week_offset = (int64_t)(pick % 2u) * 7 * 86400;
        recs[index].channel = (uint8_t)(1u + ((pick >> 2) % 2u));
        recs[index].lang[0] = ((pick >> 4) & 1u) == 0 ? 'e' : 'b';
        recs[index].lang[1] = recs[index].lang[0] == 'e' ? 'n' : 'g';
        recs[index].published_utc = 1799625600 + week_offset + (int64_t)(index * 1800u);
        (void)snprintf(recs[index].text, sizeof recs[index].text, "R%u", (unsigned)index);
    }
}

static size_t postshadow_order_render_export(const postshadow_order_rec *recs, uint32_t rec_count) {
    size_t used = 0;
    for (uint32_t pos = 0; pos < rec_count; pos++) {
        const postshadow_order_rec *rec = &recs[order_perm[pos]];
        int32_t day_num = posting_zone_day_from_civil(2027, 1, 11);
        int64_t offset = rec->published_utc - 1799625600;
        int32_t days = (int32_t)(offset / 86400);
        int32_t rem = (int32_t)(offset % 86400);
        char date_buf[11];
        int wrote;
        postshadow_format_date(day_num + days, date_buf);
        wrote = snprintf((char *)order_exp_buf + used, sizeof order_exp_buf - used,
                         "%s\t-\t%sT%02d:%02d:%02dZ\t%c%c\t%s\t\n",
                         postshadow_channel_name(rec->channel), date_buf,
                         rem / 3600, (rem % 3600) / 60, rem % 60,
                         rec->lang[0], rec->lang[1], rec->text);
        if (wrote <= 0 || (size_t)wrote >= sizeof order_exp_buf - used) return 0;
        used += (size_t)wrote;
    }
    return used;
}

static bool postshadow_order_naive_week_has_planned(const posting_zone_setting *zone, uint32_t post_count,
                                                    const postshadow_order_rec *rec) {
    int32_t rec_week = 0;
    (void)postshadow_week_monday_from_utc(zone, rec->published_utc, &rec_week);
    for (uint32_t slot = 0; slot < post_count; slot++) {
        const posts_entry *entry = &order_posts.entries[slot];
        int32_t post_week = 0;
        if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) continue;
        if (entry->channel != rec->channel) continue;
        if (entry->lang[0] != rec->lang[0] || entry->lang[1] != rec->lang[1]) continue;
        (void)postshadow_week_monday_from_utc(zone, entry->due_utc, &post_week);
        if (post_week == rec_week) return true;
    }
    return false;
}

static bool postshadow_order_naive_better(uint32_t cand_slot, uint32_t best_slot,
                                          int64_t pub_utc, bool planned) {
    const posts_entry *cand = &order_posts.entries[cand_slot];
    const posts_entry *best = &order_posts.entries[best_slot];
    if (planned) {
        uint64_t cand_dist = cand->due_utc >= pub_utc ? (uint64_t)(cand->due_utc - pub_utc)
                                                      : (uint64_t)(pub_utc - cand->due_utc);
        uint64_t best_dist = best->due_utc >= pub_utc ? (uint64_t)(best->due_utc - pub_utc)
                                                      : (uint64_t)(pub_utc - best->due_utc);
        if (cand_dist != best_dist) return cand_dist < best_dist;
        if (cand->due_utc != best->due_utc) return cand->due_utc < best->due_utc;
    }
    return memcmp(cand->post_id, best->post_id, EDITORIAL_ID_BYTES) < 0;
}

static bool postshadow_order_naive_eligible(const posting_zone_setting *zone, uint32_t slot,
                                            const postshadow_order_rec *rec, bool want_planned) {
    const posts_entry *entry = &order_posts.entries[slot];
    int32_t rec_week = 0;
    int32_t post_week = 0;
    if (order_naive_used[slot] != 0 || entry->channel != rec->channel) return false;
    if (entry->lang[0] != rec->lang[0] || entry->lang[1] != rec->lang[1]) return false;
    if ((entry->state == EDITORIAL_POST_SCHEDULED_STATE) != want_planned) return false;
    if (!want_planned) return true;
    (void)postshadow_week_monday_from_utc(zone, rec->published_utc, &rec_week);
    (void)postshadow_week_monday_from_utc(zone, entry->due_utc, &post_week);
    return post_week == rec_week;
}

static int32_t postshadow_order_naive_pick(const posting_zone_setting *zone, uint32_t post_count,
                                           const postshadow_order_rec *rec) {
    bool want_planned = postshadow_order_naive_week_has_planned(zone, post_count, rec);
    int32_t best = -1;
    for (uint32_t slot = 0; slot < post_count; slot++) {
        if (!postshadow_order_naive_eligible(zone, slot, rec, want_planned)) continue;
        if (best < 0 || postshadow_order_naive_better(slot, (uint32_t)best, rec->published_utc, want_planned)) {
            best = (int32_t)slot;
        }
    }
    if (best >= 0) order_naive_used[best] = 1u;
    return best;
}

static uint32_t postshadow_order_naive_missing(const posting_zone_setting *zone, uint32_t post_count,
                                               const postshadow_order_rec *recs, uint32_t rec_count) {
    uint32_t missing = 0;
    memset(order_naive_used, 0, sizeof order_naive_used);
    for (uint32_t index = 0; index < rec_count; index++) {
        if (postshadow_order_naive_pick(zone, post_count, &recs[index]) < 0) missing += 1u;
    }
    return missing;
}

static bool postshadow_order_run_once(const posting_zone_setting *zone, const postshadow_options *options,
                                      size_t exp_len, postshadow_kit_lines *out) {
    postshadow_log_view view = {&order_posts, &order_sched, zone};
    postshadow_print_ctx ctx;
    postshadow_kit_lines_clear(out);
    postshadow_kit_lines_clear(&order_err);
    if (!postshadow_export_parse(&order_work.exported, order_exp_buf, exp_len,
                                 postshadow_kit_lines_sink(&order_err))) return false;
    postshadow_compare_view(&view, options, &order_work);
    ctx = (postshadow_print_ctx){&order_work.report, &order_posts, &order_work, options,
                                 postshadow_kit_lines_sink(out)};
    return postshadow_print_report(&ctx);
}

static void postshadow_order_check_state(ctest_t *test, uint64_t *seed) {
    posting_zone_setting utc = {0};
    postshadow_options options;
    postshadow_order_rec recs[ORDER_MAX_ITEMS];
    uint32_t post_count = (uint32_t)(postshadow_order_rng(seed) % (ORDER_MAX_ITEMS + 1u));
    uint32_t rec_count = (uint32_t)(postshadow_order_rng(seed) % (ORDER_MAX_ITEMS + 1u));
    uint32_t naive_missing;
    postshadow_default_options(&options);
    postshadow_order_fill_posts(seed, post_count);
    postshadow_order_fill_recs(seed, recs, rec_count);
    naive_missing = postshadow_order_naive_missing(&utc, post_count, recs, rec_count);
    for (uint32_t index = 0; index < rec_count; index++) order_perm[index] = index;
    CHECK(test, postshadow_order_run_once(&utc, &options,
                                          postshadow_order_render_export(recs, rec_count), &order_base_out));
    CHECK_EQ_U64(test, order_work.report.total.missing, naive_missing);
    for (uint32_t round = 0; round < ORDER_SHUFFLES; round++) {
        for (uint32_t pos = rec_count; pos > 1u; pos--) {
            uint32_t swap_at = (uint32_t)(postshadow_order_rng(seed) % pos);
            uint32_t saved = order_perm[pos - 1u];
            order_perm[pos - 1u] = order_perm[swap_at];
            order_perm[swap_at] = saved;
        }
        CHECK(test, postshadow_order_run_once(&utc, &options,
                                              postshadow_order_render_export(recs, rec_count), &order_next_out));
        CHECK_EQ_U64(test, order_next_out.count, order_base_out.count);
        CHECK_EQ_MEM(test, order_next_out.data, order_next_out.used, order_base_out.data, order_base_out.used);
    }
}

static void postshadow_order_300_states_invariant(ctest_t *test) {
    uint64_t seed = 0x51a7f00d12345678ULL;
    for (uint32_t iter = 0; iter < ORDER_STATES; iter++) {
        postshadow_order_check_state(test, &seed);
    }
}

CTEST_SUITE("postshadow_order",
            {"states_300_order_invariant", postshadow_order_300_states_invariant})
