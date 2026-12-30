#include "apps/club/face/tests/face_posts_stage.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/venue/shared/venue_people/venue_people.h"

typedef struct stage_state_row {
    const char *name;
    const void *state;
    size_t bytes;
} stage_state_row;

static posting_view_bench stage_bench;
static posting_ask_access stage_access;
static posting_setup_state stage_owners;
static const char *stage_without;
static char stage_hex[POSTS_STAGE_HEX_BYTES];
static venue_people_people stage_people;

static const void *stage_find(const stage_state_row *rows, uint32_t count, const char *name, size_t bytes) {
    if (stage_without != NULL && strcmp(stage_without, name) == 0) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (strcmp(rows[index].name, name) == 0 && rows[index].bytes == bytes) return rows[index].state;
    }
    return NULL;
}

const void *face_posts_stage_state(void *context, const char *name, size_t bytes) {
    const stage_state_row rows[POSTS_STAGE_STATES] = {
        {"editorial.posts", posting_view_bench_posts(), sizeof(posts_state)},
        {"editorial.publications", posting_view_bench_pubs(), sizeof(publications_book)},
        {"editorial.drafting", posting_view_bench_drafting(), sizeof(drafting_state)},
        {"editorial.posting_alerts", posting_view_bench_alerts(), sizeof(posting_alerts_state)},
        {"editorial.pub_marks", posting_view_bench_marks(), sizeof(pub_marks_state)},
        {"posting.content", posting_view_bench_content(), sizeof(posting_content_state)},
        {"editorial.pub_follow", posting_view_bench_follow(), sizeof(pub_follow_state)},
        {"editorial.rules", posting_view_bench_rules(), sizeof(rules_state)},
        {"editorial.week_batch", posting_view_bench_week_batch(), sizeof(week_batch_state)},
        {"editorial.schedule", posting_view_bench_schedule(), sizeof(schedule_state)},
        {"editorial.posting_view_messages", posting_view_bench_state(), sizeof(posting_facts_state)},
        {"editorial.setup_owners", &stage_owners, sizeof(posting_setup_state)},
        {"editorial.posting_access", &stage_access, sizeof stage_access},
        {"venue.people", &stage_people, sizeof(stage_people)}};
    (void)context;
    return stage_find(rows, POSTS_STAGE_STATES, name, bytes);
}

static void stage_not_sent(uint32_t number, uint32_t slot, int64_t start_after_s) {
    posts_entry *entry = &posting_view_bench_posts()->entries[number - 1u];
    publications_record *rec = &posting_view_bench_pubs()->records[slot];
    posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, start_after_s);
    entry->due_utc = POSTING_VIEW_WAIT_KIT_NOW - 60;
    posting_view_wait_kit_pub(number, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    rec->revision = entry->revision;
    rec->due_utc = entry->due_utc;
    testfit_sure(posting_view_facts_pub_id(entry, rec->pub_id));
}

bool face_posts_stage_begin(uint8_t role) {
    if (!posting_view_wait_kit_open(&stage_bench)) return false;
    stage_without = NULL;
    memset(&stage_people, 0, sizeof stage_people);
    stage_access = (posting_ask_access){.approvers = {{.person = POSTS_STAGE_OWNER, .enabled = 1u, .used = 1u}},
                                        .editors = {{.person = POSTS_STAGE_OWNER, .role = role, .used = 1u}},
                                        .approver_count = 1u,
                                        .editor_count = 1u};
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 2 * (int64_t)POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_post(3u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[2].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 3600;
    stage_not_sent(4u, 0u, POSTING_VIEW_WAIT_KIT_DAY);
    stage_not_sent(5u, 1u, -3600);
    return true;
}

void face_posts_stage_no_approver(void) {
    stage_access.approvers[0].enabled = 0u;
}

void face_posts_stage_without(const char *state) {
    stage_without = state;
}

venue_people_people *face_posts_stage_people(void) {
    return &stage_people;
}

const char *face_posts_stage_hex(uint32_t place) {
    posting_view_bench_hex(posting_view_bench_posts()->entries[place].post_id, EDITORIAL_ID_BYTES, stage_hex);
    return stage_hex;
}
