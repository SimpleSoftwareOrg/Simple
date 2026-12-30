#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

enum { MODEL_EXPLAINED_MEMBERS = 8192, MODEL_REST_BYTES = 32 };

static char explained[MODEL_EXPLAIN_BYTES];

typedef struct model_explaining {
    model_text text;
    const model_state *state;
    recon_ref subject;
    size_t whole[MODEL_EXPLAINED_MEMBERS + 1];
    uint32_t members;
    uint32_t reserved;
} model_explaining;

static void add(model_explaining *explaining, core_str_t piece) {
    model_text *text = &explaining->text;
    if (piece.len == 0u || text->overflow) return;
    if (text->used + piece.len > MODEL_EXPLAIN_BYTES - 1u) {
        text->overflow = true;
        return;
    }
    model_put_str(text, piece);
}

static void add_word(model_explaining *explaining, const char *word) {
    add(explaining, core_str_from_cstr(word));
}

static void add_number(model_explaining *explaining, uint64_t value) {
    char shown[24];
    model_text scratch = {.text = shown, .cap = sizeof shown};
    model_put_number(&scratch, value);
    add(explaining, (core_str_t){shown, scratch.used});
}

static bool holds(const model_state *state, uint32_t match, recon_ref subject) {
    static const recon_member *members[MODEL_MEMBERS];
    size_t count = recon_members_of(state->matches, match, members, MODEL_MEMBERS);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == subject.kind && members[place]->ref == subject.ref) return true;
    }
    return false;
}

uint32_t model_match_after(const model_state *state, recon_ref subject, uint32_t match) {
    for (uint32_t next = match + 1u; next <= state->matches->n_matches; next++) {
        bool live = (state->matches->matches[next - 1u].flags & RECON_MATCH_DISSOLVED) == 0u;
        if (live && holds(state, next, subject)) return next;
    }
    return 0;
}

static bool own_transfer_match(const model_state *state, uint32_t match) {
    static const recon_member *members[MODEL_MEMBERS];
    const recon_match *record = recon_match_of(state->matches, match);
    size_t count;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) return false;
    count = recon_members_of(state->matches, match, members, MODEL_MEMBERS);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_REASON && members[place]->reason == BOOKS_REASON_OWN_TRANSFER) return true;
    }
    return false;
}

static bool amounts_pair(const model_state *state, uint32_t line, uint32_t other) {
    const books_bankbook_line_set *mine = bankbook_line_of(state->book, line);
    const books_bankbook_line_set *theirs = bankbook_line_of(state->book, other);
    int64_t mine_euro = 0;
    int64_t theirs_euro = 0;
    int32_t apart;
    if (mine == NULL || theirs->account == mine->account || theirs->void_reason != 0u) return false;
    apart = theirs->booked_day - mine->booked_day;
    if (apart < -VIEW_EXPORT_TRANSFER_DAYS || apart > VIEW_EXPORT_TRANSFER_DAYS) return false;
    if (!bankbook_line_euro(state->book, line, &mine_euro) || !bankbook_line_euro(state->book, other, &theirs_euro)) return false;
    return mine_euro + theirs_euro == 0;
}

static bool paired(const model_state *state, uint32_t line, uint32_t other) {
    recon_ref subject = {.ref = other, .kind = BOOKS_MEMBER_LINE};
    if (other == line || !amounts_pair(state, line, other)) return false;
    for (uint32_t match = model_match_after(state, subject, 0); match != 0u; match = model_match_after(state, subject, match)) {
        if (own_transfer_match(state, match)) return true;
    }
    return false;
}

static void add_own_transfer(model_explaining *explaining) {
    char shown[64];
    model_text label = {.text = shown, .cap = sizeof shown};
    if (explaining->subject.kind == BOOKS_MEMBER_LINE) {
        for (uint32_t other = 1;; other++) {
            const books_bankbook_line_set *other_line = bankbook_line_of(explaining->state->book, other);
            if (other_line == NULL) break;
            if (!paired(explaining->state, explaining->subject.ref, other)) continue;
            add_word(explaining, "own transfer ");
            model_put_account(&label, explaining->state, other_line->account);
            add(explaining, (core_str_t){shown, label.used});
            return;
        }
    }
    add_word(explaining, "in transit");
}

static void add_reason(model_explaining *explaining, const recon_member *member) {
    static const char *const reasons[] = {"", "fee", "card income", "salary", "contributions", "owner", "own transfer",
                                          "refund", "no document", "other", "vat", "other tax", "count difference"};
    char day[16];
    if (member->reason == BOOKS_REASON_OWN_TRANSFER) {
        add_own_transfer(explaining);
        return;
    }
    add_word(explaining, member->reason < 13u ? reasons[member->reason] : "other");
    if (member->reason == BOOKS_REASON_CARD_INCOME && member->night != 0) {
        model_text shown = {.text = day, .cap = sizeof day};
        model_put_day(&shown, member->night);
        add_word(explaining, " ");
        add(explaining, (core_str_t){day, shown.used});
    }
    if (member->reason == BOOKS_REASON_OTHER) {
        add_word(explaining, ": ");
        add(explaining, recon_text(explaining->state->matches, member->match, BOOKS_RECON_TEXT_NOTE));
    }
}

static void add_member(model_explaining *explaining, const recon_member *member) {
    const money_invoices_slice *invoices = explaining->state->invoices;
    if (explaining->members > 0u) add_word(explaining, " + ");
    if (member->kind == BOOKS_MEMBER_INVOICE) {
        add_word(explaining, "invoice ");
        add(explaining, money_invoices_text_of(invoices, member->ref, INVOICES_FIELD_NUMBER));
        add_word(explaining, " ");
        add(explaining, money_invoices_text_of(invoices, member->ref, INVOICES_FIELD_SUPPLIER));
        return;
    }
    if (member->kind == BOOKS_MEMBER_REQUEST) {
        add_word(explaining, "request ");
        add_number(explaining, member->ref);
        return;
    }
    add_reason(explaining, member);
}

static void add_match(model_explaining *explaining, uint32_t match) {
    static const recon_member *members[MODEL_MEMBERS];
    size_t count = recon_members_of(explaining->state->matches, match, members, MODEL_MEMBERS);
    for (size_t place = 0; place < count; place++) {
        uint8_t kind = members[place]->kind;
        if (kind != BOOKS_MEMBER_INVOICE && kind != BOOKS_MEMBER_REQUEST && kind != BOOKS_MEMBER_REASON) continue;
        add_member(explaining, members[place]);
        explaining->members++;
        explaining->whole[explaining->members] = explaining->text.overflow ? SIZE_MAX : explaining->text.used;
    }
}

static void tell_the_rest(model_explaining *explaining) {
    uint32_t shown = explaining->members;
    while (shown > 0u && explaining->whole[shown] > MODEL_EXPLAIN_BYTES - MODEL_REST_BYTES) shown--;
    explaining->text.used = shown == 0u ? 0u : explaining->whole[shown];
    explaining->text.overflow = false;
    if (shown > 0u) add_word(explaining, " + ");
    add_number(explaining, explaining->members - shown);
    add_word(explaining, " more not shown");
}

core_str_t model_explain(const model_state *state, recon_ref subject) {
    static model_explaining explaining;
    explaining.members = 0;
    explaining.text = (model_text){.text = explained, .cap = MODEL_EXPLAIN_BYTES};
    explaining.state = state;
    explaining.subject = subject;
    for (uint32_t match = model_match_after(state, subject, 0); match != 0u; match = model_match_after(state, subject, match)) {
        add_match(&explaining, match);
    }
    if (explaining.text.overflow) tell_the_rest(&explaining);
    return (core_str_t){explained, explaining.text.used};
}

bool model_documented(const model_state *state, uint32_t match) {
    static const recon_member *members[MODEL_MEMBERS];
    const recon_match *record = recon_match_of(state->matches, match);
    size_t count;
    if (record == NULL || (record->flags & RECON_MATCH_DISSOLVED) != 0u) return false;
    count = recon_members_of(state->matches, match, members, MODEL_MEMBERS);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_INVOICE) return true;
        if (members[place]->kind == BOOKS_MEMBER_REASON && members[place]->reason != BOOKS_REASON_UNDOCUMENTED) return true;
    }
    return false;
}

int64_t model_cash_without_documents(const model_state *state, int32_t month) {
    const recon_matches *book = state->matches;
    int64_t sum = 0;
    for (uint32_t place = 0; place < book->n_members; place++) {
        const recon_member *member = &book->members[place];
        const recon_match *record = recon_match_of(book, member->match);
        const recon_member *money = NULL;
        if (member->kind != BOOKS_MEMBER_REASON || member->reason != BOOKS_REASON_UNDOCUMENTED || record == NULL) continue;
        if ((record->flags & RECON_MATCH_DISSOLVED) != 0u || (record->flags & RECON_MATCH_BALANCED) == 0u) continue;
        if (recon_members_of(book, member->match, &money, 1) == 1u && money->kind == BOOKS_MEMBER_CASH &&
            eutime_month_first(money->night) == month) {
            sum -= member->amount_cents;
        }
    }
    return sum;
}
