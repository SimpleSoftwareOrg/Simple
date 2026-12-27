#include <stddef.h>

#include "apps/factory/starter/src/starter_parts.h"

static const char *const state_words[] = {"waits", "runs", "ends", "stopped", "done"};

_Static_assert(sizeof state_words / sizeof state_words[0] == STARTER_DONE + 1, "a word for each state");

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static void put_version(core_buf_t *into, const char *word, const char *name, const verbook_digest *digest) {
    put_word(into, word);
    put_word(into, name);
    if (digest == NULL) put_word(into, " none");
    if (digest != NULL) {
        core_buf_put_char(into, ' ');
        starter_hex_put(into, digest);
    }
    core_buf_put_char(into, '\n');
}

static void put_books(const starter *self, core_buf_t *into) {
    const starter_shelf *app = &self->shelves[0];
    const verbook_row *row = NULL;
    verbook_digest digest = {0};
    put_version(into, "version", "", starter_shelf_current(app, &digest) ? &digest : NULL);
    for (uint32_t place = 0; place < app->book.count; place++) {
        const verbook_row *other = &app->book.rows[place];
        if (other->state == VERBOOK_EARLIER && (row == NULL || other->number > row->number)) row = other;
    }
    put_version(into, "before", "", row == NULL ? NULL : &row->digest);
    for (uint32_t index = 0; index < self->setup.system_count; index++) {
        const char *name = self->setup.systems[index];
        const starter_part *part = starter_part_find(&self->note.attached, core_str_from_cstr(name));
        put_version(into, "system ", name, part == NULL ? NULL : &part->digest);
    }
}

static void put_status(const starter *self, core_buf_t *into) {
    put_word(into, "state ");
    put_word(into, self->program.pipe_path == NULL ? "no starter" : state_words[self->state]);
    put_word(into, self->note.proven ? "\ntrial passed\nprocess " : "\ntrial open\nprocess ");
    core_buf_put_u64(into, self->note.process);
    put_word(into, "\nrun ");
    core_buf_put_u64(into, self->note.run);
    core_buf_put_char(into, '\n');
    put_version(into, "started", "", self->note.run > 0 ? &self->note.digest : NULL);
    put_books(self, into);
    put_word(into, self->shelves[0].whole ? "store whole\n" : "store damaged\n");
    put_word(into, self->shelves[0].book.freezers != 0 ? "frozen yes\nsaid " : "frozen no\nsaid ");
    put_word(into, self->said);
    core_buf_put_char(into, '\n');
}

static bool change(starter *self, const starter_order *order) {
    starter_shelf *app = &self->shelves[0];
    const starter_act act = starter_act_now(self, STARTER_PERSON, "by the owner of the process");
    uint64_t tried = 0;
    if (order->call == STARTER_BACK) return starter_shelf_back(app, &act, &tried);
    if (order->call == STARTER_TAKE) return starter_shelf_take(app, &act, &order->digest);
    return starter_shelf_rule(app, &act, order->call);
}

static bool forget_failures(starter *self, starter_call call) {
    if (call != STARTER_BACK && call != STARTER_TAKE) return true;
    self->note.backs = 0;
    self->note.cuts = 0;
    self->note.leaves = 0;
    self->pause_ms = 0;
    (void)starter_ordered(self);
    return !self->note_whole || starter_note_keep(self);
}

void starter_order_do(starter *self, core_str_t line, core_buf_t *answer) {
    const starter_order order = starter_order_read(line);
    if (order.call == STARTER_NO_CALL) {
        put_word(answer, "refused: the orders are status, back, freeze, thaw, lift, take DIGEST\n");
    } else if (order.call == STARTER_STATUS) {
        put_status(self, answer);
    } else if (!change(self, &order)) {
        put_word(answer, "refused: ");
        put_word(answer, self->shelves[0].said);
        core_buf_put_char(answer, '\n');
    } else {
        put_word(answer, forget_failures(self, order.call) ? "done\n" : "done, but the file run cannot be written\n");
    }
}
