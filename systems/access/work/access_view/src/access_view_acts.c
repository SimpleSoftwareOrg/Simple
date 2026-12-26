#include <stdbool.h>
#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/access/work/access_view/src/access_view_glue.h"

static const char *const access_view_act_kinds[] = {
    [ACTS_NEW_VERSION] = "new version",
    [ACTS_KEY] = "key",
    [ACTS_MACHINE_IN] = "machine in",
    [ACTS_MACHINE_OUT] = "machine out",
    [ACTS_NEW_OWNER] = "new owner",
    [ACTS_NEW_PASSKEY] = "new passkey",
    [ACTS_DELETE] = "delete",
    [ACTS_STANDING_YES] = "standing yes",
    [ACTS_MONEY_LIMIT] = "money limit",
    [ACTS_PAPER_OPENER] = "paper opener",
    [ACTS_INTO_TEAM] = "into a team",
    [ACTS_FAULT_WITHOUT_GUARD] = "fault without a guard",
};

const char *access_view_act_kind_name(uint16_t kind) {
    if (kind >= ACTS_NEW_VERSION && kind <= ACTS_FAULT_WITHOUT_GUARD) return access_view_act_kinds[kind];
    return NULL;
}

const char *access_view_act_class_name(uint8_t asker_class) {
    if (asker_class == ACTS_ASKER_PERSON) return "person";
    if (asker_class == ACTS_ASKER_AGENT) return "agent";
    return asker_class == ACTS_ASKER_MACHINE ? "machine" : "somebody";
}

static uint32_t access_view_acts_count(const access_view_subject *subject, uint64_t after, bool all) {
    uint32_t found = 0;
    for (uint32_t index = 0;; index++) {
        const acts_open *act = acts_listed(subject->world.waiting, index);
        if (act == NULL) break;
        if (!all && act->act <= after) continue;
        if (access_view_sees_act(subject, act)) found++;
    }
    return found;
}

static const acts_open *access_view_next_act(const access_view_subject *subject, uint64_t after) {
    const acts_open *best = NULL;
    for (uint32_t index = 0;; index++) {
        const acts_open *act = acts_listed(subject->world.waiting, index);
        if (act == NULL) break;
        if (act->act <= after || !access_view_sees_act(subject, act)) continue;
        if (best == NULL || act->act < best->act) best = act;
    }
    return best;
}

static void access_view_put_act_asker(rows *builder, const acts_open *act) {
    if (act->asker_class == ACTS_ASKER_PERSON) {
        rows_literal(builder, "person ");
        rows_unsigned(builder, ACCESS_VIEW_KEY_BY, act->asker);
        return;
    }
    if (act->asker_class == ACTS_ASKER_AGENT) {
        rows_literal(builder, "an agent");
        if (act->asker != 0u) {
            rows_literal(builder, " of person ");
            rows_unsigned(builder, ACCESS_VIEW_KEY_BY, act->asker);
        }
        return;
    }
    rows_literal(builder, act->asker_class == ACTS_ASKER_MACHINE ? "a machine" : "somebody");
}

static void access_view_put_act_kind(rows *builder, uint16_t kind) {
    const char *name = access_view_act_kind_name(kind);
    if (name != NULL) {
        rows_literal(builder, name);
        return;
    }
    rows_literal(builder, "kind ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_KIND, kind);
}

static void access_view_put_act_body(rows *builder, const acts_open *act) {
    uint32_t text_len = access_view_cut(act->text_bytes, ACTS_TEXT_MOST);
    rows_literal(builder, ", page /door/act/");
    rows_unsigned(builder, ACCESS_VIEW_KEY_DO, act->act);
    rows_literal(builder, ":\n  ");
    rows_text(builder, ACCESS_VIEW_KEY_TEXT, (core_str_t){act->text, text_len});
    rows_literal(builder, "\n");
    if (act->person == 0u) return;
    rows_literal(builder, "  has the yes of person ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_PERSON, act->person);
    rows_literal(builder, "\n");
}

static void access_view_put_act(rows *builder, const acts_open *act) {
    rows_begin(builder, ACCESS_VIEW_SHAPE_ACT);
    rows_literal(builder, "Act ");
    rows_unsigned(builder, ACCESS_VIEW_KEY_ID, act->act);
    rows_literal(builder, " (");
    access_view_put_act_kind(builder, act->kind);
    rows_literal(builder, "), asked by ");
    access_view_put_act_asker(builder, act);
    rows_literal(builder, ", until ");
    access_view_put_moment(builder, ACCESS_VIEW_KEY_UNTIL, act->until_us);
    access_view_put_act_body(builder, act);
}

static uint32_t access_view_fill_acts_rows(rows *builder, const access_view_subject *subject, uint64_t *last) {
    uint32_t shown = 0;
    for (;;) {
        const acts_open *act = access_view_next_act(subject, *last);
        rows mark = *builder;
        if (act == NULL) break;
        access_view_put_act(builder, act);
        if (!access_view_budget_ok(builder)) {
            rows_restore(builder, &mark);
            break;
        }
        *last = act->act;
        shown++;
    }
    return shown;
}

void access_view_fill_acts(rows *builder, const void *subject) {
    const access_view_subject *view_subject = subject;
    uint32_t total = access_view_acts_count(view_subject, 0, true);
    uint64_t last = view_subject->number;
    uint32_t after_total = access_view_acts_count(view_subject, last, false);
    uint32_t shown;
    rows_begin(builder, ACCESS_VIEW_SHAPE_HEAD);
    words_put_count(builder, ACCESS_VIEW_KEY_COUNT, total, &(words_noun){"act waiting", "acts waiting"});
    rows_literal(builder, ".\n");
    shown = access_view_fill_acts_rows(builder, view_subject, &last);
    if (shown < after_total) access_view_put_more(builder, after_total - shown, last);
}
