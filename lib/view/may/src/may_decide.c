#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/src/may_internal.h"

_Static_assert(MAY_CALLER_VIEWER > CALL_CALLER_MAX, "the viewer is no caller of a call");

static const char may_says_undecided[] = "Refused: nobody has decided yet who may use this. Nothing changed.";
static const char may_says_questions[] = "Refused: this server does not check who calls, so it answers only questions. Nothing changed.";
static const char may_says_unlisted[] = "You are not on the people list. Ask an owner.";
static const char may_says_page[] = "Refused: this is done only on the page. Nothing changed.";
static const char may_says_owner[] = "Refused: only an owner can do this. Nothing changed.";

static const char may_says_viewer[] = "Not for this login.";

static bool may_area_in_force(const may_areas *areas, uint16_t area) {
    const may_area *row = may_area_of(areas, area);
    return row != NULL && row->armed != 0;
}

static bool may_need_in_force(const may_areas *areas, const may_need *need) {
    if (need->kind == MAY_OWNER && need->term[0].area == 0) return true;
    for (size_t index = 0; index < MAY_TERMS; index++) {
        if (may_area_in_force(areas, need->term[index].area)) return true;
    }
    return false;
}

static const char *may_term_text(const may_areas *areas, const may_term *term) {
    const may_area *row = may_area_of(areas, term->area);
    if (row == NULL) return may_says_undecided;
    return term->level == MAY_SEE ? row->no_see : row->no_change;
}

static const char *may_owner_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    const may_term *term = &need->term[0];
    if (asking->door == MAY_DOOR_CLAUDE && !may_need_in_force(areas, need)) return NULL;
    if ((asking->person->flags & MAY_IS_OWNER) == 0) return may_says_owner;
    if (term->area == 0 || may_holds(areas, asking, term->area, term->level)) return NULL;
    return may_term_text(areas, term);
}

static const char *may_all_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    for (size_t index = 0; index < MAY_TERMS; index++) {
        const may_term *term = &need->term[index];
        if (term->area == 0) break;
        if (!may_holds(areas, asking, term->area, term->level)) return may_term_text(areas, term);
    }
    return NULL;
}

static bool may_term_met(const may_areas *areas, const may_asking *asking, const may_term *term) {
    if (term->area == 0) return false;
    if (asking->door == MAY_DOOR_CLAUDE) return may_person_has(areas, asking, term->area, term->level);
    return may_holds(areas, asking, term->area, term->level);
}

static const char *may_any_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    if (asking->door == MAY_DOOR_CLAUDE && !may_need_in_force(areas, need)) return NULL;
    for (size_t index = 0; index < MAY_TERMS; index++) {
        if (may_term_met(areas, asking, &need->term[index])) return NULL;
    }
    return may_term_text(areas, &need->term[0]);
}

static const char *may_person_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    if (!may_person_listed(areas, asking->person)) return may_says_unlisted;
    if (need->door == MAY_DOOR_PAGE_ONLY && asking->door == MAY_DOOR_CLAUDE) return may_says_page;
    if (need->kind == MAY_BASIC || need->kind == MAY_OWN) return NULL;
    if (need->kind == MAY_OWNER) return may_owner_refusal(areas, asking, need);
    if (need->rule == MAY_ANY) return may_any_refusal(areas, asking, need);
    return may_all_refusal(areas, asking, need);
}

static const char *may_logged_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    if (asking->door != MAY_DOOR_CLAUDE) return may_says_undecided;
    if (need->writes != 0 && may_need_in_force(areas, need)) return may_says_questions;
    return need->door == MAY_DOOR_PAGE_ONLY ? may_says_page : NULL;
}

static const char *may_refusal(const may_areas *areas, const may_asking *asking, const may_need *need) {
    if (asking->door != MAY_DOOR_CLAUDE && asking->door != MAY_DOOR_PAGE) return may_says_undecided;
    if (asking->caller == CALL_CALLER_LOGGED) return may_logged_refusal(areas, asking, need);
    if (asking->caller == CALL_CALLER_PERSON) return may_person_refusal(areas, asking, need);
    return may_says_undecided;
}

static bool may_viewer_looks(const may_needs *needs, const may_asking *asking, const may_need *need) {
    if (asking->door != MAY_DOOR_PAGE || asking->person != NULL) return false;
    if (need->kind != MAY_BASIC || need->writes != 0) return false;
    return may_viewer_named(needs, core_str_from_cstr(need->action));
}

static const char *may_answer(const may_needs *needs, const may_asking *asking, const may_need *need) {
    if (asking->caller != MAY_CALLER_VIEWER) return may_refusal(needs->areas, asking, need);
    return may_viewer_looks(needs, asking, need) ? NULL : may_says_viewer;
}

may_verdict may_decide(const may_needs *needs, const may_asking *asking, core_str_t action) {
    const may_need *need = may_need_of(needs, action);
    if (asking == NULL || need == NULL) return (may_verdict){.text = may_says_undecided};
    if (may_need_fault(needs->areas, need) != NULL) return (may_verdict){.text = may_says_undecided};
    const char *text = may_answer(needs, asking, need);
    if (text != NULL) return (may_verdict){.text = text};
    bool hold = need->door == MAY_DOOR_HELD && asking->door == MAY_DOOR_CLAUDE;
    return (may_verdict){.text = "", .allowed = true, .hold = hold};
}

static bool may_argument_is(const may_argument_row *row, core_str_t action, core_str_t argument) {
    return core_str_eq(core_str_from_cstr(row->action), action) && core_str_eq(core_str_from_cstr(row->argument), argument);
}

bool may_argument(const may_needs *needs, const may_asking *asking, core_str_t action, core_str_t argument) {
    if (argument.len == 0 || !may_decide(needs, asking, action).allowed) return false;
    if (needs->arguments == NULL) return false;
    bool listed = false;
    for (size_t index = 0; index < needs->argument_count; index++) {
        const may_argument_row *row = &needs->arguments[index];
        if (!may_argument_is(row, action, argument)) continue;
        if (!may_term_empty(&row->term) && !may_holds(needs->areas, asking, row->term.area, row->term.level)) return false;
        listed = true;
    }
    return listed;
}
