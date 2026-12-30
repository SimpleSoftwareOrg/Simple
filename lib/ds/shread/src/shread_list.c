#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { LONG = 1, ALL = 2, DEEP = 8, ITSELF = 16, ABOVE_THE_TOP = 3, BLOCK = 4096, BLOCK_KILO = 4, TROUBLE = 2 };
enum { LINKS_OF_EMPTY_FOLDER = 2, NAMED_WITH_HEADINGS = 2, DOUBLE_SLASH = sizeof "//" - 1 };

typedef struct list_facts {
    const char *mode;
    uint64_t blocks;
    uint64_t links;
    uint64_t size;
} list_facts;

static bool has(const shread_run *run, unsigned flag) {
    return (run->flags & flag) != 0;
}

static void enter_stage(shread_run *run, shread_list_stage stage) {
    run->list.stage = stage;
    run->list.cursor.length = 0;
}

static uint64_t links_of(shread_run *run, const shread_spot *spot) {
    const treerows_port *tree = run->call.tree;
    treerows_cursor *cursor = &run->walk.cursor;
    treerows_entry entry = {0};
    uint64_t links = LINKS_OF_EMPTY_FOLDER;
    cursor->length = 0;
    if (spot->row != NULL) return links;
    while (tree->list(tree->context, shread_path(spot), cursor, &entry)) {
        if (shread_is_folder(entry.row)) links++;
        shread_spend(run, SHREAD_STEP);
    }
    return links;
}

static list_facts facts_of(shread_run *run, const shread_spot *spot) {
    uint64_t size = shread_size(spot->row);
    if (shread_is_folder(spot->row)) return (list_facts){"drwxr-xr-x ", BLOCK_KILO, links_of(run, spot), size};
    if (spot->row->mode == TREEROWS_LINK) return (list_facts){"lrwxrwxrwx ", 0, 1, size};
    uint64_t blocks = (size / BLOCK + (size % BLOCK != 0 ? 1u : 0u)) * BLOCK_KILO;
    return (list_facts){spot->row->mode == TREEROWS_EXECUTABLE ? "-rwxr-xr-x " : "-rw-r--r-- ", blocks, 1, size};
}

static void measure(shread_run *run, const list_facts *facts) {
    shread_list *list = &run->list;
    size_t links = shread_width(facts->links);
    size_t size = shread_width(facts->size);
    list->blocks += facts->blocks;
    if (links > list->links_width) list->links_width = links;
    if (size > list->size_width) list->size_width = size;
}

static void put_target(shread_run *run, const treerows_row *row) {
    const treerows_port *tree = run->call.tree;
    core_str_t target = {0};
    if (!tree->bytes(tree->context, row, &target)) run->not_ours = true;
    shread_put_word(run, " -> ");
    shread_put(run, target);
}

static void put_row(shread_run *run, core_str_t name, const list_facts *facts, const treerows_row *row) {
    if (has(run, LONG)) {
        shread_put_word(run, facts->mode);
        shread_put_number(run, facts->links, run->list.links_width);
        shread_put_word(run, " agent agent ");
        shread_put_number(run, facts->size, run->list.size_width);
        shread_put_word(run, " Jan  1  1970 ");
    }
    shread_put(run, name);
    if (has(run, LONG) && row != NULL && row->mode == TREEROWS_LINK) put_target(run, row);
    shread_put_word(run, "\n");
}

static shread_found find_operand(shread_run *run, bool *is_file) {
    bool follow = !has(run, LONG | ITSELF);
    shread_found found = shread_resolve(run, run->name, follow, &run->spot);
    if (follow && found == SHREAD_MISSING) found = shread_resolve(run, run->name, false, &run->spot);
    *is_file = has(run, ITSELF) || !shread_is_folder(run->spot.row);
    if (found == SHREAD_FOUND && !*is_file && run->spot.row != NULL) return SHREAD_OUTSIDE;
    return found;
}

static void check(shread_run *run) {
    shread_list *list = &run->list;
    bool is_file = false;
    if (!shread_next(run, ".")) {
        list->named = run->operands.given;
        enter_stage(run, SHREAD_LIST_FILES);
        return;
    }
    shread_found found = find_operand(run, &is_file);
    if (found != SHREAD_FOUND) {
        shread_say(run, ": cannot access '", "': ", found);
        run->exit_code = TROUBLE;
        return;
    }
    list->files += is_file ? 1u : 0u;
    list->folders += is_file ? 0u : 1u;
    if (!has(run, LONG)) return;
    list_facts facts = facts_of(run, &run->spot);
    measure(run, &facts);
}

static bool is_behind(const shread_run *run, core_str_t name, size_t index) {
    size_t last = run->list.picked;
    if (last == 0) return true;
    core_str_t before = run->call.words[last];
    return shread_is_before(before, name) || (core_str_eq(before, name) && index > last);
}

static bool pick(shread_run *run) {
    shread_operands operands = {.index = 1};
    core_str_t name = {0};
    size_t best = 0;
    if (run->bare) {
        run->name = core_str_from_cstr(".");
        best = run->list.picked == 0 ? 1u : 0u;
    }
    while (!run->bare && shread_operand(run, &operands, &name)) {
        size_t index = operands.index - 1u;
        if (!is_behind(run, name, index)) continue;
        if (best == 0 || shread_is_before(name, run->call.words[best])) best = index;
    }
    shread_spend(run, run->call.count);
    run->list.picked = best;
    if (best != 0 && !run->bare) run->name = run->call.words[best];
    return best != 0;
}

static void files(shread_run *run) {
    bool is_file = false;
    if (!pick(run)) {
        if (run->list.files != 0 && run->list.folders != 0) shread_put_word(run, "\n");
        enter_stage(run, SHREAD_LIST_FOLDERS);
        return;
    }
    if (find_operand(run, &is_file) != SHREAD_FOUND || !is_file) return;
    list_facts facts = {0};
    if (has(run, LONG)) facts = facts_of(run, &run->spot);
    put_row(run, run->name, &facts, run->spot.row);
}

static void folders(shread_run *run) {
    bool is_file = false;
    if (!pick(run)) {
        run->finished = true;
    } else if (find_operand(run, &is_file) == SHREAD_FOUND && !is_file) {
        shread_walk_begin(run);
        enter_stage(run, SHREAD_LIST_HEADING);
    }
}

static void heading(shread_run *run) {
    shread_list *list = &run->list;
    list->blocks = 0;
    list->links_width = 0;
    list->size_width = 0;
    enter_stage(run, has(run, LONG) ? SHREAD_LIST_MEASURE : SHREAD_LIST_ROWS);
    if (!has(run, DEEP) && list->named < NAMED_WITH_HEADINGS) return;
    if (list->headed) shread_put_word(run, "\n");
    list->headed = true;
    shread_put(run, shread_shown(run));
    shread_put_word(run, ":\n");
}

static core_str_t next_dot(const shread_run *run) {
    core_str_t last = {run->list.cursor.last, run->list.cursor.length};
    core_str_t dot = core_str_from_cstr(".");
    core_str_t both = core_str_from_cstr("..");
    if (!has(run, ALL) || !shread_is_before(last, both)) return (core_str_t){0};
    return shread_is_before(last, dot) ? dot : both;
}

static bool next_entry(shread_run *run, treerows_entry *entry) {
    const treerows_port *tree = run->call.tree;
    treerows_cursor *cursor = &run->list.cursor;
    core_str_t dot = next_dot(run);
    bool more = tree->list(tree->context, shread_path(&run->walk.spot), cursor, entry);
    if (dot.len == 0 || (more && shread_is_before(entry->name, dot))) return more;
    memcpy(cursor->last, dot.ptr, dot.len);
    cursor->length = dot.len;
    *entry = (treerows_entry){dot, NULL};
    return true;
}

static list_facts facts_in_folder(shread_run *run, const treerows_entry *entry) {
    run->spot = run->walk.spot;
    if (shread_is(entry->name, "..")) {
        if (!shread_climb(&run->spot)) return (list_facts){"drwxr-xr-x ", BLOCK_KILO, ABOVE_THE_TOP, SHREAD_FOLDER_SIZE};
    } else if (!shread_is(entry->name, ".")) {
        run->not_ours = !shread_add(&run->spot, entry->name);
        run->spot.row = entry->row;
    }
    return facts_of(run, &run->spot);
}

static void rows(shread_run *run, bool print) {
    treerows_entry entry = {0};
    if (!next_entry(run, &entry)) {
        enter_stage(run, !print ? SHREAD_LIST_ROWS : has(run, DEEP) ? SHREAD_LIST_ONWARD : SHREAD_LIST_FOLDERS);
        run->list.deeper = true;
        if (print) return;
        shread_put_word(run, "total ");
        shread_put_number(run, run->list.blocks, 0);
        shread_put_word(run, "\n");
        return;
    }
    if (shread_begins(entry.name, '.') && !has(run, ALL)) return;
    list_facts facts = {0};
    if (has(run, LONG)) facts = facts_in_folder(run, &entry);
    if (print) {
        put_row(run, entry.name, &facts, entry.row);
    } else {
        measure(run, &facts);
    }
}

static void cut_slashes(core_str_t *start) {
    while (start->len > 1 && start->ptr[start->len - 1u] == '/' && start->ptr[start->len - DOUBLE_SLASH] == '/') start->len--;
}

static void onward(shread_run *run) {
    cut_slashes(&run->walk.start);
    if (!shread_walk_next(run, run->list.deeper)) {
        enter_stage(run, SHREAD_LIST_FOLDERS);
        return;
    }
    run->list.deeper = false;
    if (!shread_is_folder(run->walk.spot.row)) return;
    if (shread_begins(shread_base(shread_path(&run->walk.spot)), '.') && !has(run, ALL)) return;
    run->not_ours = run->walk.spot.row != NULL;
    enter_stage(run, SHREAD_LIST_HEADING);
}

static void list_step_late(shread_run *run, shread_list_stage stage) {
    if (stage == SHREAD_LIST_HEADING) heading(run);
    else if (stage == SHREAD_LIST_MEASURE) rows(run, false);
    else if (stage == SHREAD_LIST_ROWS) rows(run, true);
    else onward(run);
}

void shread_list_step(shread_run *run) {
    shread_list_stage stage = run->list.stage;
    if (stage == SHREAD_LIST_CHECK) check(run);
    else if (stage == SHREAD_LIST_FILES) files(run);
    else if (stage == SHREAD_LIST_FOLDERS) folders(run);
    else list_step_late(run, stage);
}
