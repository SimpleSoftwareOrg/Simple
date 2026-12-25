#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

static uint32_t access_view_people_count(const access_view_subject *subject) {
    uint32_t count = access_view_cut(subject->world.members->count, PEOPLE_MOST);
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (access_view_sees(&subject->asker, SIGHT_PERSON, subject->world.members->rows[index].person)) shown++;
    }
    return shown;
}

static uint32_t access_view_person_team_count(const people_teams *teams, uint32_t person) {
    uint32_t count = access_view_cut(teams->count, PEOPLE_TEAM_ROWS_MOST);
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (teams->rows[index].person == person) shown++;
    }
    return shown;
}

static void access_view_put_source(rows *builder, const access_view_taken *taken, const people_team_row *row) {
    const access_view_took *took = access_view_took_of(taken, row->act, access_view_team_ref(row->person, row->project));
    if (took != NULL) {
        rows_literal(builder, ", taken in by person ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_BY, took->by_person);
        rows_literal(builder, "\n");
        return;
    }
    rows_literal(builder, ", by act ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ACT, row->act);
    rows_literal(builder, "\n");
}

static void access_view_put_person_teams(rows *builder, const access_view_subject *subject, uint32_t person) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (row->person != person) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_PERSON_TEAM);
        rows_literal(builder, "  project ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_PROJECT, row->project);
        rows_literal(builder, " since ");
        access_view_put_moment(builder, ACCESS_VIEW_KEY_SINCE, row->since_us);
        access_view_put_source(builder, subject->world.taken, row);
    }
}

static void access_view_put_person(rows *builder, const access_view_subject *subject, const people_person *person) {
    uint32_t teams = access_view_person_team_count(subject->world.teams, person->person);
    rows_begin(builder, ACCESS_VIEW_SHAPE_PERSON);
    rows_literal(builder, "Person ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, person->person);
    if (person->owner != 0u) {
        rows_literal(builder, ": owner, in every team.\n");
        return;
    }
    rows_literal(builder, ": member, in ");
    if (teams == 0u) {
        rows_literal(builder, "no team.\n");
        return;
    }
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, teams, &(words_noun){"team", "teams"});
    rows_literal(builder, ".\n");
    access_view_put_person_teams(builder, subject, person->person);
}

static access_view_pick access_view_next_person(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.members->count, PEOPLE_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const people_person *row = &subject->world.members->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) access_view_pick_step(&best, after, row->person, index);
    }
    return best;
}

static uint32_t access_view_people_after(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.members->count, PEOPLE_MOST);
    uint32_t left = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t person = subject->world.members->rows[index].person;
        if (person > after && access_view_sees(&subject->asker, SIGHT_PERSON, person)) left++;
    }
    return left;
}

static uint32_t access_view_fill_people_rows(rows *builder, const access_view_subject *subject, uint64_t *last) {
    uint32_t shown = 0;
    for (;;) {
        access_view_pick next = access_view_next_person(subject, *last);
        rows mark = *builder;
        if (!next.found) break;
        access_view_put_person(builder, subject, &subject->world.members->rows[next.index]);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        *last = next.key;
        shown++;
    }
    return shown;
}

void access_view_fill_people(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t total = access_view_people_count(view_subject);
    uint64_t last = view_subject->number;
    uint32_t after_total = access_view_people_after(view_subject, last);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"person", "people"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_people_rows(builder, view_subject, &last);
    if (shown < after_total) access_view_put_more(builder, after_total - shown, last);
}

static bool access_view_project_has_earlier(const access_view_subject *subject, uint32_t index) {
    uint32_t project = subject->world.teams->rows[index].project;
    for (uint32_t before = 0; before < index; before++) {
        const people_team_row *row = &subject->world.teams->rows[before];
        if (row->project == project && access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) return true;
    }
    return false;
}

static uint32_t access_view_projects_count(const access_view_subject *subject, uint64_t after, bool all) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (!access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) continue;
        if (!all && row->project <= after) continue;
        if (!access_view_project_has_earlier(subject, index)) found++;
    }
    return found;
}

static access_view_pick access_view_next_project(const access_view_subject *subject, uint64_t after) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    access_view_pick best = {0};
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) access_view_pick_step(&best, after, row->project, index);
    }
    return best;
}

static uint32_t access_view_project_members(const access_view_subject *subject, uint64_t project) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (row->project == project && access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) found++;
    }
    return found;
}

static void access_view_put_project(rows *builder, const access_view_subject *subject, uint64_t project) {
    uint32_t count = access_view_cut(subject->world.teams->count, PEOPLE_TEAM_ROWS_MOST);
    rows_begin(builder, ACCESS_VIEW_SHAPE_PROJECT);
    rows_literal(builder, "Project ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, project);
    rows_literal(builder, ": ");
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, access_view_project_members(subject, project), &(words_noun){"person", "people"});
    rows_literal(builder, ".\n");
    for (uint32_t index = 0; index < count; index++) {
        const people_team_row *row = &subject->world.teams->rows[index];
        if (row->project != project || !access_view_sees(&subject->asker, SIGHT_PERSON, row->person)) continue;
        rows_begin(builder, ACCESS_VIEW_SHAPE_PROJECT_PERSON);
        rows_literal(builder, "  person ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_PERSON, row->person);
        rows_literal(builder, " since ");
        access_view_put_moment(builder, ACCESS_VIEW_KEY_SINCE, row->since_us);
        access_view_put_source(builder, subject->world.taken, row);
    }
}

static uint32_t access_view_fill_teams_rows(rows *builder, const access_view_subject *subject, uint64_t *last) {
    uint32_t shown = 0;
    for (;;) {
        access_view_pick next = access_view_next_project(subject, *last);
        rows mark = *builder;
        if (!next.found) break;
        access_view_put_project(builder, subject, next.key);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        *last = next.key;
        shown++;
    }
    return shown;
}

void access_view_fill_teams(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t total = access_view_projects_count(view_subject, 0, true);
    uint64_t last = view_subject->number;
    uint32_t after_total = access_view_projects_count(view_subject, last, false);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"project", "projects"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_teams_rows(builder, view_subject, &last);
    if (shown > 0u && view_subject->asker.who == SIGHT_OWNER) rows_literal(builder, "Every owner belongs to every team.\n");
    if (shown < after_total) access_view_put_more(builder, after_total - shown, last);
}

static bool access_view_invite_open(const access_view_subject *subject, const people_invite *invite) {
    if (!access_view_sees(&subject->asker, SIGHT_PERSON, 0u)) return false;
    return subject->now_us == INT64_MIN || subject->now_us < invite->until_us;
}

static uint32_t access_view_invites_count(const access_view_subject *subject) {
    uint32_t count = access_view_cut(subject->world.invites->count, PEOPLE_INVITES_MOST);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (access_view_invite_open(subject, &subject->world.invites->rows[index])) found++;
    }
    return found;
}

static void access_view_put_invite(rows *builder, const people_invite *invite) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_INVITATION);
    rows_literal(builder, "Invitation ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, invite->invite);
    rows_literal(builder, ": made by person ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_BY, invite->by_person);
    rows_literal(builder, ", good until ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_UNTIL, invite->until_us);
    rows_literal(builder, ".\n");
}

static uint32_t access_view_fill_invites_rows(rows *builder, const access_view_subject *subject, uint32_t count) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < count; index++) {
        const people_invite *row = &subject->world.invites->rows[index];
        rows mark = *builder;
        if (!access_view_invite_open(subject, row)) continue;
        access_view_put_invite(builder, row);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

void access_view_fill_invitations(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t count = access_view_cut(view_subject->world.invites->count, PEOPLE_INVITES_MOST);
    uint32_t total = access_view_invites_count(view_subject);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"open invitation", "open invitations"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_invites_rows(builder, view_subject, count);
    if (shown < total) access_view_put_more_plain(builder, total - shown);
}
