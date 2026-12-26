#include "tools/landaudit/src/landaudit_internal.h"

#include <stdio.h>
#include <string.h>

void landaudit_reset(landaudit_state *state) {
    memset(state, 0, sizeof *state);
}

bool landaudit_add_finding(landaudit_state *state, const landaudit_finding_note *note) {
    if (state->finding_count >= LANDAUDIT_FINDINGS_MOST) {
        state->findings_overflow = true;
        return false;
    }
    landaudit_finding *entry = &state->findings[state->finding_count];
    memset(entry, 0, sizeof *entry);
    entry->day_index = note->day_index;
    entry->landing = note->landing;
    entry->kind = note->kind;
    if (note->commit != NULL) {
        (void)landaudit_copy_text(entry->commit, sizeof entry->commit, core_str_from_cstr(note->commit));
    }
    if (note->detail != NULL) {
        (void)landaudit_copy_text(entry->detail, sizeof entry->detail, core_str_from_cstr(note->detail));
    }
    state->finding_count += 1u;
    return true;
}

static int32_t find_group(const landaudit_state *state, uint32_t landing) {
    for (uint32_t index = 0u; index < state->group_count; index++) {
        if (state->groups[index].landing == landing) {
            return (int32_t)index;
        }
    }
    return -1;
}

static int32_t find_first_record(const landaudit_state *state, uint32_t landing) {
    for (uint32_t index = 0u; index < state->record_count; index++) {
        if (!state->records[index].duplicate && state->records[index].landing == landing) {
            return (int32_t)index;
        }
    }
    return -1;
}

static uint64_t later_day(uint64_t first, uint64_t second) {
    return first > second ? first : second;
}

static uint64_t place_finding_day(const landaudit_state *state, landaudit_commit *entry, uint64_t earliest) {
    entry->finding_day = later_day(earliest, landaudit_commit_day(entry));
    int32_t rec_idx = entry->has_mark ? find_first_record(state, entry->landing) : -1;
    if (rec_idx < 0) return earliest;
    const landaudit_record *rec = &state->records[rec_idx];
    entry->finding_day = later_day(entry->finding_day, landaudit_record_day(rec));
    return strcmp(entry->commit, rec->commit) == 0 ? entry->finding_day : earliest;
}

static void place_finding_days(landaudit_state *state) {
    uint64_t earliest = state->before_day;
    for (uint32_t index = 0u; index < state->commit_count; index++) {
        earliest = place_finding_day(state, &state->commits[index], earliest);
    }
}

static bool is_number_contained(const landaudit_state *state, uint32_t landing) {
    for (uint32_t index = 0u; index < state->record_count; index++) {
        if (state->records[index].contained && state->records[index].landing == landing) return true;
    }
    return false;
}

static void mark_against_contained(landaudit_state *state) {
    bool has_later = false;
    for (uint32_t left = state->record_count; left > 0u; left--) {
        landaudit_record *rec = &state->records[left - 1u];
        rec->number_contained = is_number_contained(state, rec->landing);
        rec->before_contained = has_later;
        has_later = has_later || rec->contained;
    }
}

void landaudit_drop_contained(landaudit_state *state) {
    mark_against_contained(state);
    uint32_t kept = 0u;
    for (uint32_t index = 0u; index < state->record_count; index++) {
        const landaudit_record *rec = &state->records[index];
        if (rec->contained) {
            state->before_day = later_day(state->before_day, landaudit_record_day(rec));
            if (rec->landing > state->before_landing) state->before_landing = rec->landing;
            continue;
        }
        if (kept != index) state->records[kept] = *rec;
        kept += 1u;
    }
    state->record_count = kept;
}

static bool has_place_in_group(const landaudit_state *state, const landaudit_group *group, uint32_t limit_idx) {
    const landaudit_commit *target = &state->commits[limit_idx];
    for (uint32_t index = group->first_idx; index < limit_idx; index++) {
        const landaudit_commit *entry = &state->commits[index];
        if (entry->has_mark && entry->landing == target->landing && entry->place == target->place) {
            return true;
        }
    }
    return false;
}

static bool emit_group_fault(landaudit_state *state, const landaudit_commit *entry, landaudit_finding_kind kind,
                             const char *detail) {
    landaudit_finding_note note = {entry->finding_day, entry->landing, kind, entry->commit, detail};
    return landaudit_add_finding(state, &note);
}

bool landaudit_group_is_complete(const landaudit_group *group) {
    return group->has_final && group->seen_count == group->total;
}

static bool add_to_existing_group(landaudit_state *state, uint32_t group_idx, uint32_t commit_idx) {
    landaudit_group *group = &state->groups[group_idx];
    const landaudit_commit *entry = &state->commits[commit_idx];
    if (group_idx + 1u != state->group_count) {
        return emit_group_fault(state, entry, LANDAUDIT_FIND_DUPLICATE_NUMBER, "non_contiguous");
    }
    if (entry->total != group->total) {
        return emit_group_fault(state, entry, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, "bad_total");
    }
    if (has_place_in_group(state, group, commit_idx)) {
        return emit_group_fault(state, entry, LANDAUDIT_FIND_DUPLICATE_NUMBER, "duplicate_place");
    }
    group->seen_count += 1u;
    group->last_idx = commit_idx;
    if (entry->place == entry->total) {
        group->final_idx = commit_idx;
        group->has_final = true;
    }
    return true;
}

static void start_group(landaudit_state *state, uint32_t commit_idx) {
    const landaudit_commit *entry = &state->commits[commit_idx];
    landaudit_group *group = &state->groups[state->group_count];
    group->landing = entry->landing;
    group->first_idx = commit_idx;
    group->last_idx = commit_idx;
    group->final_idx = commit_idx;
    group->total = entry->total;
    group->seen_count = 1u;
    group->has_final = (entry->place == entry->total);
    state->group_count += 1u;
}

static bool handle_one_commit(landaudit_state *state, uint32_t commit_idx) {
    const landaudit_commit *entry = &state->commits[commit_idx];
    if (!entry->has_mark) {
        landaudit_finding_note note = {entry->finding_day, 0u, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, entry->commit,
                                       landmark_fault_text(entry->mark_fault)};
        return landaudit_add_finding(state, &note);
    }
    int32_t existing = find_group(state, entry->landing);
    if (existing >= 0) {
        return add_to_existing_group(state, (uint32_t)existing, commit_idx);
    }
    start_group(state, commit_idx);
    return true;
}

bool landaudit_group_commits(landaudit_state *state) {
    for (uint32_t index = 0u; index < state->commit_count; index++) {
        if (!handle_one_commit(state, index)) {
            return false;
        }
    }
    for (uint32_t index = 0u; index < state->group_count; index++) {
        const landaudit_group *group = &state->groups[index];
        if (!landaudit_group_is_complete(group)) {
            const landaudit_commit *first = &state->commits[group->first_idx];
            landaudit_finding_note note = {first->finding_day, group->landing, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING,
                                           first->commit, "incomplete_landing"};
            if (!landaudit_add_finding(state, &note)) return false;
        }
    }
    return true;
}

static bool mark_duplicate_records(landaudit_state *state) {
    for (uint32_t index = 0u; index < state->record_count; index++) {
        landaudit_record *rec = &state->records[index];
        rec->duplicate = find_first_record(state, rec->landing) != (int32_t)index;
        if (!rec->duplicate && !rec->number_contained) continue;
        landaudit_finding_note note = {later_day(state->before_day, landaudit_record_day(rec)), rec->landing,
                                       LANDAUDIT_FIND_DUPLICATE_NUMBER, rec->commit, "duplicate_record"};
        if (!landaudit_add_finding(state, &note)) return false;
    }
    return true;
}

static bool check_group_proofs(landaudit_state *state, const landaudit_group *group, const landaudit_record *rec) {
    uint32_t stop_idx = group->last_idx + 1u;
    for (uint32_t index = group->first_idx; index < stop_idx; index++) {
        const landaudit_commit *entry = &state->commits[index];
        if (!entry->has_mark || entry->landing != group->landing) continue;
        if (has_place_in_group(state, group, index)) continue;
        if (strcmp(entry->question, rec->question) != 0) {
            landaudit_finding_note note = {entry->finding_day, group->landing, LANDAUDIT_FIND_UNKNOWN_PROOF,
                                           entry->commit, entry->question};
            if (!landaudit_add_finding(state, &note)) return false;
        }
    }
    return true;
}

static bool check_group_commit(landaudit_state *state, const landaudit_group *group, const landaudit_record *rec) {
    const landaudit_commit *final_commit = &state->commits[group->final_idx];
    if (!group->has_final || strcmp(final_commit->commit, rec->commit) == 0) return true;
    char detail[LANDAUDIT_DETAIL_BYTES + 1];
    (void)snprintf(detail, sizeof detail, "branch_has:%s", final_commit->commit);
    landaudit_finding_note note = {final_commit->finding_day, group->landing, LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT,
                                   rec->commit, detail};
    return landaudit_add_finding(state, &note);
}

static bool check_group_against_record(landaudit_state *state, const landaudit_group *group,
                                       const landaudit_record *rec) {
    const landaudit_commit *final_commit = &state->commits[group->final_idx];
    if (group->has_final && strcmp(final_commit->tree, rec->tree) != 0) {
        landaudit_finding_note note = {final_commit->finding_day, group->landing, LANDAUDIT_FIND_WRONG_TREE,
                                       final_commit->commit, rec->tree};
        if (!landaudit_add_finding(state, &note)) return false;
    }
    return check_group_commit(state, group, rec) && check_group_proofs(state, group, rec);
}

static bool compare_one_group(landaudit_state *state, const landaudit_group *group, bool *has_seen,
                              uint32_t *max_rec_idx) {
    const landaudit_commit *final_commit = &state->commits[group->final_idx];
    int32_t rec_pos = find_first_record(state, group->landing);
    if (rec_pos < 0) {
        return emit_group_fault(state, final_commit, LANDAUDIT_FIND_COMMIT_WITHOUT_LANDING, "no_record");
    }
    uint32_t rec_idx = (uint32_t)rec_pos;
    if (!check_group_against_record(state, group, &state->records[rec_idx])) return false;
    if (state->records[rec_idx].before_contained || (*has_seen && rec_idx < *max_rec_idx)) {
        return emit_group_fault(state, final_commit, LANDAUDIT_FIND_ORDER_DIFFERS, "out_of_order");
    }
    *has_seen = true;
    *max_rec_idx = rec_idx;
    return true;
}

static bool compare_groups_to_records(landaudit_state *state) {
    bool has_seen = false;
    uint32_t max_rec_idx = 0u;
    for (uint32_t index = 0u; index < state->group_count; index++) {
        if (!compare_one_group(state, &state->groups[index], &has_seen, &max_rec_idx)) {
            return false;
        }
    }
    return true;
}

static bool is_day_over(uint64_t start_s, uint64_t later_s) {
    return later_s > start_s && later_s - start_s > LANDAUDIT_SECONDS_IN_DAY;
}

static bool check_undo_reading(landaudit_state *state, const landaudit_record *rec) {
    if (rec->undo_kind != LANDAUDIT_UNDO_RULE) {
        return true;
    }
    const char *detail = NULL;
    if (!rec->has_read_after) {
        detail = is_day_over(rec->landed_s, state->now_s) ? "no_read_after" : NULL;
    } else if (rec->read_after_s < rec->landed_s) {
        detail = "read_before_landed";
    } else if (is_day_over(rec->landed_s, rec->read_after_s)) {
        detail = "read_after_24h";
    }
    if (detail == NULL) return true;
    landaudit_finding_note note = {landaudit_record_day(rec), rec->landing, LANDAUDIT_FIND_UNREAD_UNDO, rec->commit, detail};
    return landaudit_add_finding(state, &note);
}

static bool check_records_against_branch(landaudit_state *state) {
    for (uint32_t index = 0u; index < state->record_count; index++) {
        const landaudit_record *rec = &state->records[index];
        if (rec->duplicate) continue;
        if (find_group(state, rec->landing) < 0) {
            landaudit_finding_note note = {landaudit_record_day(rec), rec->landing, LANDAUDIT_FIND_LANDING_WITHOUT_COMMIT,
                                           rec->commit, "missing_on_branch"};
            if (!landaudit_add_finding(state, &note)) return false;
        }
        if (!check_undo_reading(state, rec)) return false;
    }
    return true;
}

void landaudit_sort_u32(uint32_t *values, uint32_t count) {
    for (uint32_t outer = 1u; outer < count; outer++) {
        uint32_t key = values[outer];
        uint32_t inner = outer;
        while (inner > 0u && values[inner - 1u] > key) {
            values[inner] = values[inner - 1u];
            inner -= 1u;
        }
        values[inner] = key;
    }
}

static uint64_t day_of_landing(const landaudit_state *state, uint32_t landing) {
    int32_t grp_idx = find_group(state, landing);
    if (grp_idx >= 0) {
        return state->commits[state->groups[grp_idx].final_idx].finding_day;
    }
    int32_t rec_idx = find_first_record(state, landing);
    if (rec_idx >= 0) {
        return landaudit_record_day(&state->records[rec_idx]);
    }
    return 0u;
}

static bool emit_gap(landaudit_state *state, uint32_t start, uint32_t stop, uint64_t day_index) {
    for (uint32_t num = start; num < stop; num++) {
        landaudit_finding_note note = {day_index, num, LANDAUDIT_FIND_MISSING_NUMBER, NULL, "gap"};
        if (!landaudit_add_finding(state, &note)) return false;
    }
    return true;
}

static uint32_t collect_present_numbers(landaudit_state *state) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < state->group_count; index++) {
        state->present_numbers[count] = state->groups[index].landing;
        count += 1u;
    }
    for (uint32_t index = 0u; index < state->record_count; index++) {
        if (!state->records[index].duplicate) {
            state->present_numbers[count] = state->records[index].landing;
            count += 1u;
        }
    }
    if (state->before_landing > 0u) {
        state->present_numbers[count] = state->before_landing;
        count += 1u;
    }
    state->present_count = count;
    return count;
}

static bool check_missing_numbers(landaudit_state *state) {
    uint32_t count = collect_present_numbers(state);
    landaudit_sort_u32(state->present_numbers, count);
    for (uint32_t index = 1u; index < count; index++) {
        uint32_t prev = state->present_numbers[index - 1u];
        uint32_t next = state->present_numbers[index];
        if (next <= state->before_landing) continue;
        if (next - prev > 1u && !emit_gap(state, prev + 1u, next, day_of_landing(state, next))) {
            return false;
        }
    }
    return true;
}

bool landaudit_compare(landaudit_state *state, uint64_t now_s) {
    state->now_s = now_s;
    place_finding_days(state);
    if (!landaudit_group_commits(state) || !mark_duplicate_records(state)) return false;
    if (!compare_groups_to_records(state) || !check_records_against_branch(state)) return false;
    return check_missing_numbers(state) && landaudit_count_days(state);
}
