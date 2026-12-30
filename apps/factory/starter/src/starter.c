#include "apps/factory/starter/starter.h"

#include <string.h>

#include "apps/factory/starter/src/starter_parts.h"

enum { HEAR_LAST = 256 };

static const char *const reasons[] = {"it ended as asked",  "it crashed in its trial",  "it did not get ready in time",
                                      "it ended unseen",    "it cannot be started",     "its file is not whole"};

_Static_assert(sizeof reasons / sizeof reasons[0] == STARTER_NOT_WHOLE + 1, "a reason for each end");

static const uint64_t STARTER_BACKOFF_FACTOR = 2u;

void starter_wait(starter *self, bool longer) {
    const starter_times *times = &self->setup.times;
    uint64_t pause = 0;
    if (longer) {
        pause = self->pause_ms > 0 ? STARTER_BACKOFF_FACTOR * self->pause_ms : times->pause_ms;
        if (pause > times->pause_most_ms) pause = times->pause_most_ms;
        self->pause_ms = pause;
    }
    self->next_ms = starter_now(self) + pause;
    self->state = STARTER_WAITS;
}

static void note_left(starter *self, const char *name, const verbook_digest *digest) {
    uint32_t place = 0;
    while (self->note.left.count == STARTER_SYSTEMS && place < STARTER_SYSTEMS) {
        const starter_part part = self->note.left.rows[place];
        if (starter_shelf_of(self, core_str_from_cstr(part.name)) == NULL) starter_part_drop(&self->note.left, core_str_from_cstr(part.name));
        place++;
    }
    if (!starter_part_put(&self->note.left, core_str_from_cstr(name), digest)) starter_says(self, "a system cannot be kept back: ", name);
}

static void leave_system(starter *self, const starter_part *part) {
    const core_str_t name = core_str_from_cstr(part->name);
    const starter_act act = starter_act_now(self, 0, "the program crashed with it");
    const bool last = self->note.leaves == STARTER_LEAVES_MOST;
    starter_shelf *shelf = starter_shelf_of(self, name);
    verbook_digest current = {0};
    uint64_t tried = 0;
    if (shelf == NULL || !starter_shelf_current(shelf, &current)) return;
    if (!last && (!starter_same(&current, &part->digest) || starter_shelf_back(shelf, &act, &tried))) return;
    note_left(self, part->name, &current);
}

static void leave_systems(starter *self) {
    for (uint32_t index = 0; index < self->note.attached.count; index++) {
        const starter_part part = self->note.attached.rows[index];
        leave_system(self, &part);
        starter_says(self, "a crash: the old version is used of the system ", part.name);
    }
    self->note.attached.count = 0;
}

static void go_back(starter *self, starter_end end) {
    starter_shelf *app = &self->shelves[0];
    const starter_act act = starter_act_now(self, 0, reasons[end]);
    uint64_t tried = self->note.backs;
    if (starter_shelf_back(app, &act, &tried)) {
        self->note.backs = tried;
        starter_says(self, "back to the version before: ", reasons[end]);
        starter_wait(self, false);
        return;
    }
    starter_says(self, app->no_way ? "stopped, no version is left: " : "cannot go back: ", app->said);
    if (app->no_way) self->state = STARTER_STOPPED;
    else starter_wait(self, true);
}

void starter_judged(starter *self, starter_end end) {
    const starter_next next = starter_judge(&self->note, end);
    if (next == STARTER_LEAVE_SYSTEMS || (next != STARTER_FINISH && self->note.leaves == STARTER_LEAVES_MOST)) leave_systems(self);
    if (next == STARTER_FINISH) {
        self->state = STARTER_DONE;
    } else if (next == STARTER_AGAIN) {
        starter_says(self, "the same version starts again: ", reasons[end]);
        starter_wait(self, true);
    } else if (next == STARTER_LEAVE_SYSTEMS) {
        starter_wait(self, false);
    } else if (next == STARTER_GO_BACK) {
        go_back(self, end);
    } else {
        self->state = STARTER_STOPPED;
        starter_says(self, "stopped, the versions before do not run either: ", reasons[end]);
    }
    if (!starter_note_keep(self)) starter_says(self, "the file run cannot be written", NULL);
}

static void attach(starter *self, const starter_part *part) {
    const core_str_t name = core_str_from_cstr(part->name);
    const starter_act act = starter_act_now(self, 0, "attached by the program");
    starter_shelf *shelf = starter_shelf_of(self, name);
    verbook_digest current = {0};
    if (shelf == NULL || !starter_part_put(&self->note.attached, name, &part->digest)) {
        starter_says(self, "the program attached a system that is not known: ", part->name);
        return;
    }
    if (starter_shelf_current(shelf, &current) && starter_same(&current, &part->digest)) {
        starter_part_drop(&self->note.left, name);
        return;
    }
    if (!starter_shelf_take(shelf, &act, &part->digest)) starter_says(self, "an attached system is not taken: ", shelf->said);
}

static void detach(starter *self, const starter_part *part) {
    const core_str_t name = core_str_from_cstr(part->name);
    const starter_shelf *shelf = starter_shelf_of(self, name);
    verbook_digest current = {0};
    starter_part_drop(&self->note.attached, name);
    if (shelf != NULL && starter_shelf_current(shelf, &current)) note_left(self, part->name, &current);
}

static bool obey(starter *self, const starter_word *word) {
    const bool ready = word->say == STARTER_SAYS_READY && self->note.stage == STARTER_RUNS;
    if (ready) self->note.stage = STARTER_READY;
    if (word->say == STARTER_SAYS_ENDING && self->note.why == STARTER_WHY_NOT) self->note.why = STARTER_WHY_PROGRAM;
    if (word->say == STARTER_SAYS_ATTACHED) attach(self, &word->part);
    if (word->say == STARTER_SAYS_DETACHED) detach(self, &word->part);
    return ready || (word->say != STARTER_NOTHING && word->say != STARTER_SAYS_READY);
}

static void hear_once(starter *self) {
    core_str_t line;
    bool news = false;
    while (starter_program_line(&self->program, &line)) {
        const starter_word word = starter_word_read(line);
        if (obey(self, &word)) news = true;
    }
    if (news && !starter_note_keep(self)) starter_says(self, "the file run cannot be written", NULL);
    starter_program_heard(&self->program);
}

static void hear(starter *self, uint32_t most) {
    for (uint32_t time = 0; time < most && starter_program_peek(&self->program); time++) hear_once(self);
}

static bool other_wanted(starter *self) {
    verbook_digest wanted = {0};
    return starter_wanted(self, &wanted) && !starter_same(&wanted, &self->note.digest);
}

void starter_note_order(starter *self) {
    const bool finishes = self->state == STARTER_ENDING && self->note.why == STARTER_WHY_PERSON;
    if (!finishes && self->note.stage != STARTER_IDLE && other_wanted(self)) self->note.why = STARTER_WHY_OTHER;
}

bool starter_ordered(starter *self) {
    starter_note_order(self);
    return self->note.why == STARTER_WHY_OTHER;
}

static bool asked_to_end(const starter *self) {
    return self->note.why == STARTER_WHY_PERSON || self->note.why == STARTER_WHY_PROGRAM;
}

static void rest(starter *self) {
    starter_rest(&self->note);
    starter_wait(self, false);
}

static starter_end end_of(const starter *self, starter_life life) {
    if (self->note.why == STARTER_WHY_LATE) return STARTER_LATE;
    if (asked_to_end(self) || life == STARTER_ENDED_BY_PERSON) return STARTER_CLEAN;
    return life == STARTER_ENDED_WELL && self->note.stage == STARTER_READY ? STARTER_CLEAN : STARTER_CRASH;
}

static void ended(starter *self, starter_life life) {
    hear(self, HEAR_LAST);
    starter_program_forget(&self->program);
    if (starter_ordered(self)) rest(self);
    else starter_judged(self, end_of(self, life));
}

static void end_because(starter *self, starter_why why) {
    self->note.why = why;
    if (self->note.ends_ms == 0) self->note.ends_ms = starter_now(self);
    self->state = STARTER_ENDING;
    if (!starter_note_keep(self)) starter_says(self, "the file run cannot be written", NULL);
    self->program.asked_ms = self->note.ends_ms;
    starter_program_ask(&self->program, starter_now(self), self->setup.times.end_ms);
}

static bool passed(starter *self, uint64_t wait_ms) {
    const uint64_t now = starter_now(self);
    return now >= self->note.begun_ms && now - self->note.begun_ms >= wait_ms;
}

static void settle(starter *self) {
    if (self->settled || self->note.stage != STARTER_READY || !passed(self, self->setup.times.trial_ms)) return;
    self->settled = true;
    self->note.proven = true;
    self->note.backs = 0;
    self->note.cuts = 0;
    self->note.leaves = 0;
    self->pause_ms = 0;
    if (!starter_note_keep(self)) starter_says(self, "the file run cannot be written", NULL);
}

static void live(starter *self) {
    const starter_life life = starter_program_look(&self->program);
    if (life != STARTER_LIVES) {
        ended(self, life);
        return;
    }
    hear(self, 1);
    if (starter_ordered(self)) end_because(self, STARTER_WHY_OTHER);
    else if (self->note.why != STARTER_WHY_NOT) return;
    else if (self->note.stage == STARTER_RUNS && passed(self, self->setup.times.ready_ms)) end_because(self, STARTER_WHY_LATE);
    else settle(self);
}

static void ending(starter *self) {
    const starter_life life = starter_program_look(&self->program);
    if (life != STARTER_LIVES) {
        ended(self, life);
        return;
    }
    hear(self, 1);
    starter_program_ask(&self->program, starter_now(self), self->setup.times.end_ms);
}

static bool own_note(const starter *self) {
    return self->note_whole && self->note.key == self->key;
}

static starter_finding find_any(starter *self) {
    const starter_finding found = starter_program_any(&self->program, self->note.key);
    return found == STARTER_GONE && self->note.key != self->key ? starter_program_any(&self->program, self->key) : found;
}

static starter_finding find_program(starter *self) {
    const starter_note *note = &self->note;
    starter_mark mark = {.key = note->key, .run = note->run, .fresh = note->stage == STARTER_BEGINS};
    if (!own_note(self)) return find_any(self);
    if (note->process == 0 || note->process > INT32_MAX || !starter_same_boot(self)) return STARTER_GONE;
    mark.process = (int64_t)note->process;
    return starter_program_find(&self->program, &mark);
}

static void after_death(starter *self) {
    const bool begun = self->note.stage == STARTER_RUNS || self->note.stage == STARTER_READY;
    starter_end end = begun && starter_same_boot(self) ? STARTER_CRASH : STARTER_UNSEEN;
    if (self->note.why == STARTER_WHY_LATE) end = STARTER_LATE;
    if (self->note.stage == STARTER_IDLE || asked_to_end(self) || starter_ordered(self)) rest(self);
    else starter_judged(self, end);
}

void starter_recover(starter *self) {
    const bool own = own_note(self);
    const starter_finding found = find_program(self);
    if (found == STARTER_UNSURE || (found == STARTER_FOUND_IT && !own)) {
        starter_says(self, "a program may run that is not in the file run: nothing is started", NULL);
        starter_wait(self, true);
        return;
    }
    self->known = true;
    self->note_whole = true;
    self->note.key = self->key;
    if (found == STARTER_GONE) {
        if (own) after_death(self);
        else rest(self);
        return;
    }
    if (self->note.stage == STARTER_BEGINS) self->note.stage = STARTER_RUNS;
    self->state = STARTER_LIVE;
    if (self->note.why != STARTER_WHY_NOT && self->note.why != STARTER_WHY_PROGRAM) end_because(self, self->note.why);
}

bool starter_open(starter *self, const starter_setup *setup) {
    memset(self, 0, sizeof *self);
    starter_program_init(&self->program, self->pipe_path);
    if (setup->system_count > STARTER_SYSTEMS) return false;
    self->setup = *setup;
    if (!starter_load(self, setup->folder) || !starter_path(self, self->pipe_path, "pipe", "")) return false;
    return starter_listen(self);
}

starter_state starter_turn(starter *self, uint32_t most_ms) {
    if (self->state == STARTER_WAITS && starter_now(self) >= self->next_ms) {
        if (self->known) starter_begin(self);
        else starter_recover(self);
    } else if (self->state == STARTER_LIVE) {
        live(self);
    } else if (self->state == STARTER_ENDING) {
        ending(self);
    } else if (self->state == STARTER_STOPPED && other_wanted(self)) {
        starter_wait(self, false);
    }
    if (self->state == STARTER_DONE) return self->state;
    starter_serve(self);
    starter_sleep(self, most_ms);
    return self->state;
}

void starter_end_program(starter *self) {
    if (!self->known) starter_recover(self);
    if (self->state != STARTER_LIVE && self->state != STARTER_ENDING) {
        self->state = STARTER_DONE;
        return;
    }
    end_because(self, STARTER_WHY_PERSON);
}

void starter_close(starter *self) {
    if (self->listener.sys != NULL && punix_is_listening(&self->listener) && punix_close(&self->listener) != PUNIX_OK) {
        starter_says(self, "the socket is not closed", NULL);
    }
    starter_program_forget(&self->program);
    starter_unload(self);
}
