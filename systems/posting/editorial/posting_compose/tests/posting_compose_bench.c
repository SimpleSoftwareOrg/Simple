#include "lib/base/core/narrow.h"
#include "rt/require.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"
#include "systems/posting/editorial/alert_book/alert_book.h"

#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"

enum {
    COMPOSE_BENCH_AREA = 262144,
    COMPOSE_BENCH_JOURNAL = 524288,
    COMPOSE_BENCH_SCRATCH = 163840,
    COMPOSE_BENCH_STEP = 131072
};

static _Alignas(16) unsigned char compose_bench_area[COMPOSE_BENCH_AREA];
static _Alignas(16) unsigned char compose_bench_journal[COMPOSE_BENCH_JOURNAL];
static _Alignas(16) unsigned char compose_bench_scratch[COMPOSE_BENCH_SCRATCH];
static _Alignas(16) unsigned char compose_bench_sent[CALL_REQUEST_BYTES + CALL_ARGS_MAX];
static _Alignas(16) unsigned char compose_bench_kept[EDITORIAL_POST_DRAFTED_BYTES + EDITORIAL_TEXT_MAX];
static posting_ask_access compose_bench_access_state;
static posts_state compose_bench_posts_state;
static rules_state compose_bench_rules_state;
static posting_content_state compose_bench_content_state;
static publications_state compose_bench_publications_state;
static drafting_state compose_bench_drafting_state;
static posting_alerts_state compose_bench_alerts_state;
static pub_follow_state compose_bench_follow_state;
static pub_marks_state compose_bench_marks_state;
static evtest_kit compose_bench_kit;

static const ev_selector compose_stub_access_sel[] = {
    {.name = "editorial.posting_access", .bytes = sizeof(posting_ask_access)}};
static const ev_selector compose_stub_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector compose_stub_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector compose_stub_content_sel[] = {
    {.name = "posting.content", .bytes = sizeof(posting_content_state)}};

static const ev_selector compose_stub_publications_sel[] = {
    {.name = "editorial.publications", .offset = offsetof(publications_state, book), .bytes = sizeof(publications_book)}};

static const ev_module compose_stub_publications = {
    .name = "editorial.publications", .selectors = compose_stub_publications_sel, .selector_count = 1,
    .state_bytes = sizeof(publications_state)};
static const ev_selector compose_stub_drafting_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};

static const ev_module compose_stub_drafting = {
    .name = "editorial.drafting", .selectors = compose_stub_drafting_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_selector compose_stub_alerts_sel[] = {
    {.name = "editorial.posting_alerts", .bytes = sizeof(posting_alerts_state)}};
static const ev_module compose_stub_alerts = {
    .name = "editorial.posting_alerts", .selectors = compose_stub_alerts_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_alerts_state)};
static const ev_selector compose_stub_follow_sel[] = {
    {.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_module compose_stub_follow = {
    .name = "editorial.pub_follow", .selectors = compose_stub_follow_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_follow_state)};
static const ev_selector compose_stub_marks_sel[] = {
    {.name = "editorial.pub_marks", .bytes = sizeof(pub_marks_state)}};
static const ev_module compose_stub_marks = {
    .name = "editorial.pub_marks", .selectors = compose_stub_marks_sel, .selector_count = 1,
    .state_bytes = sizeof(pub_marks_state)};
static const ev_module compose_stub_access = {
    .name = "editorial.posting_ask", .selectors = compose_stub_access_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_ask_access)};
static const ev_module compose_stub_posts = {
    .name = "editorial.posts", .selectors = compose_stub_posts_sel, .selector_count = 1,
    .state_bytes = sizeof(posts_state)};
static const ev_module compose_stub_rules = {
    .name = "editorial.rules", .selectors = compose_stub_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};
static const ev_module compose_stub_content = {
    .name = "posting.content", .selectors = compose_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};

static const ev_instance compose_bench_instances[] = {
    {.module = &posting_compose_module},
    {.module = &compose_stub_access, .state = &compose_bench_access_state,
     .state_bytes = sizeof compose_bench_access_state},
    {.module = &compose_stub_posts, .state = &compose_bench_posts_state,
     .state_bytes = sizeof compose_bench_posts_state},
    {.module = &compose_stub_rules, .state = &compose_bench_rules_state,
     .state_bytes = sizeof compose_bench_rules_state},
    {.module = &compose_stub_publications, .state = &compose_bench_publications_state,
     .state_bytes = sizeof compose_bench_publications_state},
    {.module = &compose_stub_drafting, .state = &compose_bench_drafting_state,
     .state_bytes = sizeof compose_bench_drafting_state},
    {.module = &compose_stub_alerts, .state = &compose_bench_alerts_state,
     .state_bytes = sizeof compose_bench_alerts_state},
    {.module = &compose_stub_follow, .state = &compose_bench_follow_state,
     .state_bytes = sizeof compose_bench_follow_state},
    {.module = &compose_stub_marks, .state = &compose_bench_marks_state,
     .state_bytes = sizeof compose_bench_marks_state},
};

static const ev_instance compose_bench_shared[] = {
    {.module = &compose_stub_content, .state = &compose_bench_content_state,
     .state_bytes = sizeof compose_bench_content_state},
};

static const ev_subsystem compose_bench_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = compose_bench_instances,
    .instance_count = sizeof compose_bench_instances / sizeof compose_bench_instances[0]};

static const ev_kind_ref compose_bench_inputs[] = {{EDITORIAL_CALL_ASKED, &call_asked_entry}};

static void compose_bench_person(uint32_t slot, uint32_t person, uint8_t role) {
    editorial_posting_editor_set event = {.person = person, .role = role};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof event, .seq = slot};
    rigor_require(posting_ask_fold(&compose_bench_access_state, &head, &event));
}

bool posting_compose_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &compose_bench_subsystem,
                            .shared = compose_bench_shared, .shared_count = 1u,
                            .module = "editorial.posting_compose", .area = compose_bench_area,
                            .area_bytes = sizeof compose_bench_area, .scratch = compose_bench_scratch,
                            .scratch_bytes = sizeof compose_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = compose_bench_journal, .journal_bytes = sizeof compose_bench_journal,
                               .step_bytes = COMPOSE_BENCH_STEP, .inputs = compose_bench_inputs, .input_count = 1u};
    memset(&compose_bench_kit, 0, sizeof compose_bench_kit);
    if (evtest_kit_open(&compose_bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    memset(&compose_bench_publications_state, 0, sizeof compose_bench_publications_state);
    posting_ask_init(&compose_bench_access_state);
    rules_state_init(&compose_bench_rules_state);
    compose_bench_person(1u, POSTING_COMPOSE_BENCH_EDITOR, POSTING_ROLE_EDITOR);
    compose_bench_person(2u, POSTING_COMPOSE_BENCH_READER, POSTING_ROLE_READER);
    posting_compose_bench_channel(1u, 0u, 1u);
    return true;
}

posts_state *posting_compose_bench_posts(void) {
    return &compose_bench_posts_state;
}

rules_state *posting_compose_bench_rules(void) {
    return &compose_bench_rules_state;
}

posting_content_state *posting_compose_bench_content(void) {
    return &compose_bench_content_state;
}

uint32_t posting_compose_bench_total(void) {
    return evtest_output_count(&compose_bench_kit.bench);
}

static bool compose_bench_find(uint16_t kind, uint32_t *seen, ev_head *head, const unsigned char **payload) {
    uint32_t count = posting_compose_bench_total();
    *seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head current;
        const unsigned char *bytes = NULL;
        if (!evtest_output(&compose_bench_kit.bench, index, &current, &bytes) || current.kind != kind) continue;
        *head = current;
        *payload = bytes;
        *seen += 1u;
    }
    return *seen > 0;
}

publications_book *posting_compose_bench_publications(void) {
    return &compose_bench_publications_state.book;
}

void posting_compose_bench_base(const char *folder) {
    size_t width = strlen(folder);
    if (width > sizeof compose_bench_content_state.image_base) return;
    memcpy(compose_bench_content_state.image_base, folder, width);
    rigor_require(core_narrow_u16(width, &compose_bench_content_state.image_base_bytes));
    compose_bench_content_state.has_image_base = width > 0 ? 1u : 0u;
}

bool posting_compose_bench_picture(editorial_post_images_set *change, posting_pictures_image *row) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    if (!compose_bench_find(EDITORIAL_POST_IMAGES_SET, &seen, &head, &payload)) return false;
    if (head.len != sizeof *change + sizeof *row) return false;
    memcpy(change, payload, sizeof *change);
    memcpy(row, payload + sizeof *change, sizeof *row);
    return true;
}

void posting_compose_bench_channel(uint8_t channel, uint16_t text_max_chars, uint8_t enabled) {
    posting_content_channel *slot = &compose_bench_content_state.channels[channel - 1u];
    memset(slot, 0, sizeof *slot);
    slot->desc.channel = channel;
    slot->desc.service = CHANNELS_SERVICE_BOT;
    slot->desc.text_max_chars = text_max_chars;
    slot->has_desc = 1u;
    slot->has_set = 1u;
    slot->enabled = enabled;
}

evtest_rc posting_compose_bench_submit(const posting_compose_bench_call *call) {
    call_request request;
    uint32_t args_bytes = 0;
    evtest_event event;
    if (call->args.len > CALL_ARGS_MAX) return EVTEST_ARG;
    memcpy(&args_bytes, &call->args.len, sizeof args_bytes);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9u, .person = call->person, .tool = call->tool, .caller = call->caller};
    request.starts = 1u;
    request.address = (call_address){.system = 7u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = args_bytes;
    memcpy(compose_bench_sent, &request, sizeof request);
    if (args_bytes > 0) memcpy(compose_bench_sent + sizeof request, call->args.ptr, args_bytes);
    event = (evtest_event){.kind = EDITORIAL_CALL_ASKED, .len = CALL_REQUEST_BYTES + args_bytes,
                           .payload = compose_bench_sent, .time_us = 1000000};
    if (compose_bench_kit.journal_used + COMPOSE_BENCH_STEP > sizeof compose_bench_journal) {
        compose_bench_kit.journal_used = 0;
    }
    return evtest_kit_step(&compose_bench_kit, &event);
}

evtest_rc posting_compose_bench_ask(const char *args) {
    posting_compose_bench_call call = {.args = core_str_from_cstr(args), .person = POSTING_COMPOSE_BENCH_EDITOR,
                                       .tool = 22u, .caller = CALL_CALLER_PERSON};
    return posting_compose_bench_submit(&call);
}

uint32_t posting_compose_bench_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    return compose_bench_find(kind, &seen, &head, &payload) ? seen : 0;
}

bool posting_compose_bench_reply(char out[POSTING_COMPOSE_BENCH_REPLY_BYTES], uint8_t *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    call_reply reply;
    core_buf_t text;
    if (!compose_bench_find(EDITORIAL_CALL_REPLY, &seen, &head, &payload) || head.len < sizeof reply) return false;
    memcpy(&reply, payload, sizeof reply);
    *is_error = reply.is_error;
    if (!core_buf_init(&text, out, POSTING_COMPOSE_BENCH_REPLY_BYTES - 1u)) return false;
    if (rows_render(payload + sizeof reply, head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return false;
    out[text.len] = '\0';
    return true;
}

uint32_t posting_compose_bench_reply_overflow(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    call_reply reply;
    if (!compose_bench_find(EDITORIAL_CALL_REPLY, &seen, &head, &payload) || head.len < sizeof reply) return UINT32_MAX;
    memcpy(&reply, payload, sizeof reply);
    return reply.overflow;
}

bool posting_compose_bench_audit(editorial_posting_audited *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    if (!compose_bench_find(EDITORIAL_POSTING_AUDITED, &seen, &head, &payload) || head.len != sizeof *out) return false;
    memcpy(out, payload, sizeof *out);
    return true;
}

bool posting_compose_bench_wanted(posting_compose_bench_draft *out) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    if (!compose_bench_find(EDITORIAL_DRAFT_WANTED, &seen, &head, &payload)) return false;
    if (head.len < sizeof out->wanted) return false;
    memcpy(&out->wanted, payload, sizeof out->wanted);
    out->text = (core_str_t){.ptr = (const char *)payload + sizeof out->wanted, .len = head.len - sizeof out->wanted};
    return true;
}

static void compose_bench_keep_picture(void) {
    static editorial_post_images_set change;
    static posting_pictures_image row;
    static posting_pictures_held held;
    posting_pictures_change book_change;
    ev_head head = {.kind = EDITORIAL_POST_IMAGES_SET, .len = sizeof change + sizeof row, .seq = 1u};
    if (!posting_compose_bench_picture(&change, &row)) return;
    memcpy(compose_bench_kept, &change, sizeof change);
    memcpy(compose_bench_kept + sizeof change, &row, sizeof row);
    rigor_require(posts_fold(&compose_bench_posts_state, &head, compose_bench_kept));
    book_change = posting_pictures_change_of(&change, &row, sizeof row);
    rigor_require(posting_pictures_set(&compose_bench_content_state.pictures, &book_change, &held) == POSTING_PICTURES_OK);
}

bool posting_compose_bench_keep(void) {
    static posting_compose_bench_draft draft;
    ev_head head = {.kind = EDITORIAL_POST_DRAFTED, .seq = 1u, .time_us = 1000000};
    if (!posting_compose_bench_wanted(&draft) || draft.text.len > EDITORIAL_TEXT_MAX) return false;
    compose_bench_keep_picture();
    head.len = EDITORIAL_POST_DRAFTED_BYTES + draft.wanted.text_bytes;
    memcpy(compose_bench_kept, &draft.wanted, EDITORIAL_POST_DRAFTED_BYTES);
    memcpy(compose_bench_kept + EDITORIAL_POST_DRAFTED_BYTES, draft.text.ptr, draft.text.len);
    return posts_fold(&compose_bench_posts_state, &head, compose_bench_kept);
}
