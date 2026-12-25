#include <string.h>

#include "systems/posting/editorial/post_names/post_names.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

enum { POSTS_DAYS_MAX = 8 };

static bool has_not_left(const posting_content_pub *pub) {
    if (pub->used == 0 || pub->is_closed != 0) return false;
    return pub->state == EDITORIAL_PUB_DUE_STATE || (pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE && pub->sent.has_left == 0);
}

static bool still_leaves(const posting_content_pub *pub) {
    return has_not_left(pub) && pub->due_utc != 0 && pub->mode != EDITORIAL_MODE_MANUAL;
}

static bool is_approved(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const posts_entry *post_of(const posting_setup_facts *facts, const posting_content_pub *pub) {
    const posts_entry *entry = posts_find(facts->posts, pub->post_id);
    return entry != NULL && entry->revision == pub->revision && is_approved(entry) ? entry : NULL;
}

static bool is_to_go_out(const posting_setup_facts *facts, const posts_entry *entry) {
    const schedule_entry *plan = schedule_find(facts->schedule, entry->post_id);
    if (!is_approved(entry) || (plan != NULL && plan->missed != 0)) return false;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &facts->content->pubs[slot];
        if (pub->used == 0 || pub->revision != entry->revision || memcmp(pub->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (!has_not_left(pub)) return false;
    }
    return true;
}

static bool day_turns_quiet(const rules_state *rules, const posting_setup_quiet *quiet, uint8_t channel, int32_t local_day) {
    if (rules_quiet_at(rules, channel, local_day) != 0) return false;
    if (quiet->channel == 0) return quiet->local_day == local_day;
    return quiet->channel == channel && ((quiet->weekdays >> rules_weekday(local_day)) & 1u) != 0;
}

static bool meets_a_quiet_day(const posting_setup_run *run, const posting_setup_quiet *quiet, const posting_content_pub *pub) {
    const rules_state *rules = run->facts.rules;
    const int32_t today = rules_local_day(&rules->zone, run->now_us / 1000000);
    const int32_t last = rules_local_day(&rules->zone, pub->due_utc + schedule_missed_limit(run->facts.schedule));
    for (int32_t ahead = 0; ahead < POSTS_DAYS_MAX; ahead++) {
        if (ahead > 0 && today + ahead > last) return false;
        if (day_turns_quiet(rules, quiet, pub->channel, today + ahead)) return true;
    }
    return false;
}

void posting_setup_finish_quiet(posting_setup_run *run, const posting_setup_audit_spec *spec, const posting_setup_quiet *quiet) {
    static const char LEAD[] = "These posts are due already and have not left. On a quiet day they do not go out. "
                               "Withdraw a post that should not go out at all:\n";
    const post_names_tables tables = {.content = run->facts.content, .drafting = run->facts.drafting};
    post_names_list list = post_names_list_open(run->scratch->show_buf, sizeof run->scratch->show_buf, spec->text);
    posting_setup_audit_spec told = *spec;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &tables.content->pubs[slot];
        const posts_entry *entry = still_leaves(pub) ? post_of(&run->facts, pub) : NULL;
        if (entry != NULL && meets_a_quiet_day(run, quiet, pub)) post_names_list_add(&list, LEAD, &tables, entry);
    }
    told.text = post_names_list_end(&list);
    posting_setup_finish(run, &told);
}

void posting_setup_finish_approver(posting_setup_run *run, const posting_setup_audit_spec *spec, uint32_t person) {
    static const char LEAD[] = "The approvals of this person stay valid, so these posts still go out. Withdraw a post that should not go out:\n";
    const post_names_tables tables = {.content = run->facts.content, .drafting = run->facts.drafting};
    post_names_list list = post_names_list_open(run->scratch->show_buf, sizeof run->scratch->show_buf, spec->text);
    posting_setup_audit_spec told = *spec;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &run->facts.posts->entries[slot];
        if (entry->approver == person && is_to_go_out(&run->facts, entry)) post_names_list_add(&list, LEAD, &tables, entry);
    }
    told.text = post_names_list_end(&list);
    posting_setup_finish(run, &told);
}
