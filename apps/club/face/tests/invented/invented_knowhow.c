#include "apps/club/face/tests/invented/invented_knowhow.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"

enum {
    INVENTED_KNOWHOW_MICROS = 1000000,
    INVENTED_KNOWHOW_OLD_GAP_S = 3600,
    INVENTED_KNOWHOW_LONG_BODY = 43328u,
    INVENTED_KNOWHOW_TARGET_BODY = 9000u,
    INVENTED_KNOWHOW_STAGE_BYTES = KNOWHOW_TEXT_MAX + sizeof(knowhow_article_set),
    INVENTED_KNOWHOW_STAGE_AT = KNOWHOW_KEEP_POOL_BYTES - INVENTED_KNOWHOW_STAGE_BYTES,
    INVENTED_KNOWHOW_FULL_TITLE_BYTES = 48u,
    INVENTED_KNOWHOW_REGULAR_WRITES = 6u,
    INVENTED_KNOWHOW_HOSTILE_PART_MAX = 256u
};

typedef struct invented_knowhow_spec {
    uint32_t article;
    uint32_t version;
    uint16_t category;
    uint8_t access;
    uint8_t is_long_body;
    int32_t age_s;
    uint32_t reserved;
    const char *title;
    const char *body;
    const char *steps;
    const char *tags;
} invented_knowhow_spec;

typedef struct invented_knowhow_sizes {
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint16_t steps_bytes;
    uint16_t tags_bytes;
} invented_knowhow_sizes;

const invented_family invented_family_knowhow = {.name = "knowhow", .steps = NULL, .step_count = 0};

static const char INVENTED_KNOWHOW_EN_PARA[] =
    "Keep the bar counter clean, check every seal, label open bottles with the opening day, "
    "and write down any missing item before locking the back door. ";

static const char INVENTED_KNOWHOW_BG_PARA[] =
    "\xD0\x9F\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB5\xD1\x80\xD0\xB8 "
    "\xD0\xB1\xD0\xB0\xD1\x80\xD0\xB0, \xD0\xB7\xD0\xB0\xD1\x82\xD0\xB2\xD0\xBE\xD1\x80\xD0\xB8 "
    "\xD0\xB1\xD1\x83\xD1\x82\xD0\xB8\xD0\xBB\xD0\xBA\xD0\xB8\xD1\x82\xD0\xB5 \xD0\xB8 "
    "\xD0\xB7\xD0\xB0\xD0\xBF\xD0\xB8\xD1\x88\xD0\xB8 \xD0\xB2\xD1\x81\xD1\x8F\xD0\xBA\xD0\xB0 "
    "\xD0\xBB\xD0\xB8\xD0\xBF\xD1\x81\xD0\xB0 \xD0\xBF\xD1\x80\xD0\xB5\xD0\xB4\xD0\xB8 "
    "\xD0\xB7\xD0\xB0\xD0\xBA\xD0\xBB\xD1\x8E\xD1\x87\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xB5. ";

static const char INVENTED_KNOWHOW_HEADING_PART[] =
    "# Venue handbook\n"
    "## Bar points\n"
    "- Check ice wells\n"
    "- Check clean glasses\n"
    "- Check fresh garnishes\n"
    "1. Count tills first\n"
    "2. Clean coffee machine\n"
    "3. Lock cellar door\n"
    "## Guide text\n";

static const char INVENTED_KNOWHOW_FULL_TITLE[] =
    "\xD0\x9D\xD0\xB0\xD1\x80\xD1\x8A\xD1\x87\xD0\xBD\xD0\xB8\xD0\xBA ";

static const invented_knowhow_spec INVENTED_KNOWHOW_REGULAR[INVENTED_KNOWHOW_REGULAR_WRITES] = {
    {INVENTED_ART_CLOSING, 1u, INVENTED_KNOWHOW_CAT_BAR, KNOWHOW_ACCESS_STAFF, 0u, INVENTED_KNOWHOW_OLD_GAP_S, 0u,
     "Closing the bar", "Initial closing routine for the evening team.",
     "Clear glasses\nWipe bar top\nEmpty ice wells", "bar,closing"},
    {INVENTED_ART_CLOSING, 2u, INVENTED_KNOWHOW_CAT_BAR, KNOWHOW_ACCESS_STAFF, 0u, 0, 0u,
     "Closing the bar", "Close every till and check the cellar before leaving.",
     "Clear glasses\nWipe bar top\nEmpty ice wells\nWash coffee group\nCount cash till\nLock cellar door",
     "bar,closing"},
    {INVENTED_ART_BARREL, 1u, INVENTED_KNOWHOW_CAT_BAR, KNOWHOW_ACCESS_STAFF, 0u, 0, 0u,
     "Changing a barrel", "Swap an empty keg safely and bleed foam until clear.",
     "Close gas valve\nLift coupler\nAttach fresh keg\nOpen gas valve", "bar,cellar"},
    {INVENTED_ART_OWNERS, 1u, INVENTED_KNOWHOW_CAT_GUIDE, KNOWHOW_ACCESS_OWNERS, 0u, 0, 0u,
     "MARKED_OWNERS safe procedure", "MARKED_OWNERS count notes and keep the log locked.",
     "MARKED_OWNERS unlock safe\nMARKED_OWNERS sign sheet", "MARKED_OWNERS"},
    {INVENTED_ART_ARCHIVED, 1u, INVENTED_KNOWHOW_CAT_GUIDE, KNOWHOW_ACCESS_STAFF, 0u, 0, 0u,
     "Old door checklist", "Old checklist kept for reference only.",
     "Check door list", "door,old"},
    {INVENTED_ART_LONG, 1u, INVENTED_KNOWHOW_CAT_GUIDE, KNOWHOW_ACCESS_STAFF, 1u, 0, 0u,
     "Venue handbook and Cyrillic guide", "Guide body",
     "Read section one\nRead section two", "handbook,guide"}};

static bool invented_knowhow_words_valid(invented_words words) {
    return words == INVENTED_SHORT || words == INVENTED_LONG || words == INVENTED_HOSTILE || words == INVENTED_EMPTY ||
           words == INVENTED_FULL;
}

static void invented_knowhow_dispatch(invented_knowhow_stores *stores, const ev_head *head, const void *payload) {
    void *targets[3] = {stores->book, stores->text, stores->receipts};
    for (uint16_t sel = 0u; sel < knowhow_keep_module.selector_count; sel++) {
        const ev_selector *selector = &knowhow_keep_module.selectors[sel];
        for (uint16_t idx = 0u; idx < selector->fold_count; idx++) {
            const ev_fold *fold = &selector->folds[idx];
            if (fold->kind == head->kind) {
                fold->fold(targets[sel], head, payload);
            }
        }
    }
}

typedef struct invented_knowhow_ctx {
    invented_words words;
    uint32_t turn;
    int64_t time_us;
} invented_knowhow_ctx;

typedef struct invented_knowhow_part_req {
    char *dest;
    const char *plain;
    uint32_t limit;
    uint32_t is_body;
} invented_knowhow_part_req;

static bool invented_knowhow_text_holds(core_str_t text, bool is_body) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0u;
    while (place < text.len) {
        size_t width = json_utf8_seq_len(bytes + place, text.len - place);
        unsigned char byte = bytes[place];
        bool ok_ctrl = byte > 0x1Fu && byte != 0x7Fu;
        if (width == 0u || (width == 1u && !ok_ctrl && !(is_body && (byte == '\n' || byte == '\t')))) {
            return false;
        }
        place += width;
    }
    return true;
}

static bool invented_knowhow_fold(invented_knowhow_stores *stores, const ev_head *head, const void *payload) {
    uint32_t book_before = stores->book->unapplied;
    uint32_t text_before = stores->text->dropped;
    uint32_t rcpt_before = stores->receipts->unapplied;
    invented_knowhow_dispatch(stores, head, payload);
    return stores->book->unapplied == book_before && stores->text->dropped == text_before &&
           stores->receipts->unapplied == rcpt_before;
}

static uint16_t invented_knowhow_copy(char *dest, uint32_t limit, const char *plain) {
    size_t length = strlen(plain);
    if (length > limit) {
        length = limit;
    }
    memcpy(dest, plain, length);
    return testfit_u16(length);
}

static uint16_t invented_knowhow_fill_hostile(char *dest, uint32_t limit, bool is_body, uint32_t *turn) {
    core_buf_t room;
    uint32_t bound = limit < INVENTED_KNOWHOW_HOSTILE_PART_MAX ? limit : INVENTED_KNOWHOW_HOSTILE_PART_MAX;
    for (uint32_t attempt = 0u; attempt < INVENTED_HOSTILES; attempt++) {
        uint32_t number = (*turn % INVENTED_HOSTILES) + 1u;
        core_str_t text;
        *turn = *turn + 1u;
        if (bound < 2u || !core_buf_init(&room, dest, bound)) {
            return 0u;
        }
        text = invented_hostile(number, bound - 1u, &room);
        if (!core_buf_overflow(&room) && text.len > 0u && invented_knowhow_text_holds(text, is_body)) {
            return testfit_u16(text.len);
        }
    }
    return 0u;
}

static uint16_t invented_knowhow_fill_long(char *dest, uint32_t limit) {
    core_buf_t room;
    core_str_t text;
    if (limit < 2u || !core_buf_init(&room, dest, limit)) {
        return 0u;
    }
    text = invented_sentence(INVENTED_LONG, limit - 1u, &room);
    if (core_buf_overflow(&room) || text.len == 0u) {
        return 0u;
    }
    return testfit_u16(text.len);
}

static bool invented_knowhow_append_para(core_buf_t *room, uint32_t limit, uint32_t toggle) {
    const char *para = (toggle % 2u) == 0u ? INVENTED_KNOWHOW_EN_PARA : INVENTED_KNOWHOW_BG_PARA;
    core_str_t piece = core_str_from_cstr(para);
    if (core_buf_len(room) + piece.len > limit) {
        return false;
    }
    core_buf_put_str(room, piece);
    if ((toggle % 4u) == 3u) {
        core_buf_put_str(room, core_str_from_cstr("\n\n"));
    }
    return true;
}

static uint16_t invented_knowhow_build_guide(char *dest, uint32_t limit) {
    core_buf_t room;
    uint32_t toggle = 0u;
    if (!core_buf_init(&room, dest, limit)) {
        return 0u;
    }
    core_buf_put_str(&room, core_str_from_cstr(INVENTED_KNOWHOW_HEADING_PART));
    while (!core_buf_overflow(&room) && core_buf_len(&room) < INVENTED_KNOWHOW_TARGET_BODY) {
        if (!invented_knowhow_append_para(&room, limit, toggle)) {
            break;
        }
        toggle++;
    }
    return core_buf_overflow(&room) ? 0u : testfit_u16(core_buf_len(&room));
}

static uint16_t invented_knowhow_write_part(const invented_knowhow_part_req *req, invented_knowhow_ctx *ctx) {
    if (ctx->words == INVENTED_HOSTILE) {
        return invented_knowhow_fill_hostile(req->dest, req->limit, req->is_body != 0u, &ctx->turn);
    }
    if (ctx->words == INVENTED_LONG) {
        return invented_knowhow_fill_long(req->dest, req->limit);
    }
    return invented_knowhow_copy(req->dest, req->limit, req->plain);
}

static bool invented_knowhow_pack(char *tail, const invented_knowhow_spec *spec, invented_knowhow_ctx *ctx,
                                  invented_knowhow_sizes *sizes) {
    uint32_t body_limit = ctx->words == INVENTED_LONG ? INVENTED_KNOWHOW_LONG_BODY : KNOWHOW_TEXT_MAX;
    invented_knowhow_part_req req = {tail, spec->title, KNOWHOW_TITLE_MAX, 0u};
    sizes->title_bytes = invented_knowhow_write_part(&req, ctx);
    uint32_t used = sizes->title_bytes;
    if (sizes->title_bytes < KNOWHOW_TITLE_MIN) {
        return false;
    }
    bool custom = spec->is_long_body != 0u && ctx->words == INVENTED_SHORT;
    invented_knowhow_part_req body_req = {tail + used, spec->body, body_limit, 1u};
    sizes->body_bytes = custom ? invented_knowhow_build_guide(body_req.dest, KNOWHOW_TEXT_MAX - used)
                               : invented_knowhow_write_part(&body_req, ctx);
    used += sizes->body_bytes;
    invented_knowhow_part_req steps_req = {tail + used, spec->steps, KNOWHOW_STEPS_MAX, 1u};
    sizes->steps_bytes = invented_knowhow_write_part(&steps_req, ctx);
    used += sizes->steps_bytes;
    invented_knowhow_part_req tags_req = {tail + used, spec->tags, KNOWHOW_TAGS_MAX, 0u};
    sizes->tags_bytes = invented_knowhow_write_part(&tags_req, ctx);
    return used + sizes->tags_bytes <= KNOWHOW_TEXT_MAX;
}

static uint32_t invented_knowhow_make_head(knowhow_article_set *event, const invented_knowhow_spec *spec,
                                           const invented_knowhow_sizes *sizes) {
    uint16_t list[4] = {sizes->title_bytes, sizes->body_bytes, sizes->steps_bytes, sizes->tags_bytes};
    *event = (knowhow_article_set){.article = spec->article,
                                   .version = spec->version,
                                   .editor = INVENTED_KNOWHOW_AUTHOR,
                                   .category = spec->category,
                                   .access = spec->access,
                                   .title_bytes = sizes->title_bytes,
                                   .body_bytes = sizes->body_bytes,
                                   .steps_bytes = sizes->steps_bytes,
                                   .tags_bytes = sizes->tags_bytes};
    return testfit_u32(sizeof *event) + knowhow_keep_total(list);
}

static bool invented_knowhow_fold_kind(invented_knowhow_stores *stores, uint16_t kind, const void *payload,
                                       const ev_head *meta) {
    ev_head head = {.len = meta->len, .kind = kind, .seq = 1u, .time_us = meta->time_us};
    return invented_knowhow_fold(stores, &head, payload);
}

static bool invented_knowhow_stage_fits(uint32_t used) {
    uint32_t need = KNOWHOW_TEXT_MAX + KNOWHOW_KEEP_GAPS;
    return need <= INVENTED_KNOWHOW_STAGE_AT && used <= INVENTED_KNOWHOW_STAGE_AT - need;
}

static bool invented_knowhow_put_article(invented_knowhow_stores *stores, const invented_knowhow_spec *spec,
                                         invented_knowhow_ctx *ctx) {
    char *stage = stores->text->pool + INVENTED_KNOWHOW_STAGE_AT;
    knowhow_article_set event;
    invented_knowhow_sizes sizes = {0};
    int64_t time_us = ((int64_t)INVENTED_NOW_S - spec->age_s) * INVENTED_KNOWHOW_MICROS;
    ev_head head = {.kind = KNOWHOW_ARTICLE_SET, .seq = 1u, .time_us = time_us};
    bool folded = false;
    if (!invented_knowhow_stage_fits(stores->text->used)) {
        return false;
    }
    if (invented_knowhow_pack(stage + sizeof event, spec, ctx, &sizes)) {
        head.len = invented_knowhow_make_head(&event, spec, &sizes);
        memcpy(stage, &event, sizeof event);
        folded = invented_knowhow_fold(stores, &head, stage);
    }
    memset(stage, 0, INVENTED_KNOWHOW_STAGE_BYTES);
    return folded;
}

static bool invented_knowhow_mark_access(invented_knowhow_stores *stores, int64_t now_us) {
    knowhow_readers_set everyone = {
        .article = INVENTED_ART_CLOSING, .editor = INVENTED_KNOWHOW_AUTHOR, .everyone = 1u};
    knowhow_required_set bar = {
        .article = INVENTED_ART_BARREL, .editor = INVENTED_KNOWHOW_AUTHOR, .roles = KNOWHOW_ROLE_BAR};
    knowhow_archived archived = {
        .article = INVENTED_ART_ARCHIVED, .editor = INVENTED_KNOWHOW_AUTHOR, .archived = 1u};
    ev_head meta_readers = {.len = sizeof everyone, .time_us = now_us};
    ev_head meta_req = {.len = sizeof bar, .time_us = now_us};
    ev_head meta_arch = {.len = sizeof archived, .time_us = now_us};
    return invented_knowhow_fold_kind(stores, KNOWHOW_READERS_SET, &everyone, &meta_readers) &&
           invented_knowhow_fold_kind(stores, KNOWHOW_REQUIRED_SET, &bar, &meta_req) &&
           invented_knowhow_fold_kind(stores, KNOWHOW_ARCHIVED, &archived, &meta_arch);
}

static bool invented_knowhow_mark_links(invented_knowhow_stores *stores, int64_t now_us) {
    static const uint32_t targets[3] = {INVENTED_ART_CLOSING, INVENTED_ART_OWNERS, INVENTED_ART_ARCHIVED};
    for (uint32_t index = 0u; index < 3u; index++) {
        knowhow_linked link = {.article = INVENTED_ART_BARREL,
                               .target = targets[index],
                               .editor = INVENTED_KNOWHOW_AUTHOR,
                               .linked = 1u};
        ev_head meta = {.len = sizeof link, .time_us = now_us};
        if (!invented_knowhow_fold_kind(stores, KNOWHOW_LINKED, &link, &meta)) {
            return false;
        }
    }
    return true;
}

static bool invented_knowhow_mark_checks(invented_knowhow_stores *stores, int32_t today, int64_t now_us) {
    knowhow_checked fresh = {.article = INVENTED_ART_CLOSING,
                             .version = 2u,
                             .checker = INVENTED_KNOWHOW_AUTHOR,
                             .day = today - INVENTED_KNOWHOW_FRESH_GAP_DAYS};
    knowhow_checked stale = {.article = INVENTED_ART_BARREL,
                             .version = 1u,
                             .checker = INVENTED_KNOWHOW_AUTHOR,
                             .day = today - INVENTED_KNOWHOW_STALE_GAP_DAYS};
    ev_head meta = {.len = sizeof fresh, .time_us = now_us};
    return invented_knowhow_fold_kind(stores, KNOWHOW_CHECKED, &fresh, &meta) &&
           invented_knowhow_fold_kind(stores, KNOWHOW_CHECKED, &stale, &meta);
}

static bool invented_knowhow_apply_reads(invented_knowhow_stores *stores, int64_t now_us) {
    knowhow_read old_read = {.article = INVENTED_ART_CLOSING, .version = 1u, .person = INVENTED_KNOWHOW_READER_OLD};
    knowhow_read new_read = {.article = INVENTED_ART_CLOSING, .version = 2u, .person = INVENTED_KNOWHOW_READER_NEW};
    ev_head meta = {.len = sizeof old_read, .time_us = now_us};
    return invented_knowhow_fold_kind(stores, KNOWHOW_READ, &old_read, &meta) &&
           invented_knowhow_fold_kind(stores, KNOWHOW_READ, &new_read, &meta);
}

static bool invented_knowhow_fill_regular(invented_knowhow_stores *stores, invented_words words) {
    int64_t now_us = (int64_t)INVENTED_NOW_S * INVENTED_KNOWHOW_MICROS;
    int32_t today = eutime_local_day(INVENTED_NOW_S, INVENTED_OFFSET_S);
    invented_knowhow_ctx ctx = {.words = words, .turn = 0u, .time_us = now_us};
    for (uint32_t index = 0u; index < INVENTED_KNOWHOW_REGULAR_WRITES; index++) {
        if (!invented_knowhow_put_article(stores, &INVENTED_KNOWHOW_REGULAR[index], &ctx)) {
            return false;
        }
    }
    if (!invented_knowhow_mark_access(stores, now_us) || !invented_knowhow_mark_links(stores, now_us) ||
        !invented_knowhow_mark_checks(stores, today, now_us) || !invented_knowhow_apply_reads(stores, now_us)) {
        return false;
    }
    return stores->book->count == 5u && stores->text->count == 5u;
}

static bool invented_knowhow_full_title(uint32_t index, char title[INVENTED_KNOWHOW_FULL_TITLE_BYTES]) {
    core_buf_t room;
    if (!core_buf_init(&room, title, INVENTED_KNOWHOW_FULL_TITLE_BYTES)) {
        return false;
    }
    core_buf_put_str(&room, core_str_from_cstr(INVENTED_KNOWHOW_FULL_TITLE));
    core_buf_put_u64(&room, index + 1u);
    if (core_buf_overflow(&room) || core_buf_len(&room) >= INVENTED_KNOWHOW_FULL_TITLE_BYTES) {
        return false;
    }
    title[core_buf_len(&room)] = '\0';
    return true;
}

static bool invented_knowhow_fill_full(invented_knowhow_stores *stores) {
    char title[INVENTED_KNOWHOW_FULL_TITLE_BYTES];
    for (uint32_t index = 0u; index < INVENTED_KNOWHOW_FULL_COUNT; index++) {
        if (!invented_knowhow_full_title(index, title) ||
            !invented_knowhow_put_plain(stores, INVENTED_ART_FULL_FIRST + index, title,
                                        "Full guide body for page count check.")) {
            return false;
        }
    }
    return stores->book->count == INVENTED_KNOWHOW_FULL_COUNT && stores->text->count == INVENTED_KNOWHOW_FULL_COUNT;
}

bool invented_knowhow_put_plain(invented_knowhow_stores *stores, uint32_t article, const char *title,
                                const char *body) {
    invented_knowhow_ctx ctx = {.words = INVENTED_SHORT, .turn = 0u, .time_us = 0};
    invented_knowhow_spec spec = {.article = article,
                                  .version = 1u,
                                  .category = INVENTED_KNOWHOW_CAT_BAR,
                                  .access = KNOWHOW_ACCESS_STAFF,
                                  .title = title,
                                  .body = body,
                                  .steps = "Step",
                                  .tags = "tag"};
    if (stores == NULL || stores->book == NULL || stores->text == NULL || stores->receipts == NULL ||
        title == NULL || body == NULL) {
        return false;
    }
    return invented_knowhow_put_article(stores, &spec, &ctx);
}

bool invented_knowhow_fill(invented_words words, invented_knowhow_stores *stores) {
    if (stores == NULL || stores->book == NULL || stores->text == NULL || stores->receipts == NULL ||
        !invented_knowhow_words_valid(words)) {
        return false;
    }
    memset(stores->book, 0, sizeof *stores->book);
    memset(stores->text, 0, sizeof *stores->text);
    memset(stores->receipts, 0, sizeof *stores->receipts);
    if (words == INVENTED_EMPTY) {
        return true;
    }
    if (words == INVENTED_FULL) {
        return invented_knowhow_fill_full(stores);
    }
    return invented_knowhow_fill_regular(stores, words);
}
