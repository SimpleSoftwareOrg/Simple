#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/treeput/tests/treeput_kit.h"

enum { NODES = 512, NAME_ROOM = 32, HANDLES = 1000, SLOT = 1, LISTED = 3, ROUNDS = 12, ERRORS = 4, ACTIONS = 8, CHANGES = 16, FIXED_NODES = 3 };

typedef enum node_kind { NODE_FREE = 0, NODE_FOLDER, NODE_PLAIN, NODE_PROGRAM, NODE_LINK } node_kind;

typedef struct node {
    node_kind kind;
    uint32_t parent;
    uint32_t opened;
    size_t length;
    char name[NAME_ROOM];
    char bytes[TREEPUTKIT_TEXT_ROOM];
} node;

typedef struct fuzz_world {
    const uint8_t *data;
    size_t size;
    size_t used;
    uint32_t calls_left;
    int error;
    bool stays;
    bool faulty;
    bool damaged;
    bool refused;
    uint32_t current;
} fuzz_world;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static node nodes[NODES];
static fuzz_world world;
static treeput folder;
static treeputkit_tree trees[2];
static treeputkit_version versions[2];

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next(void) {
    return world.used < world.size ? world.data[world.used++] : 0;
}

static bool fails(void) {
    if (!world.faulty) return false;
    if (world.calls_left != 0) {
        world.calls_left--;
        return false;
    }
    world.faulty = world.stays;
    return true;
}

static uint32_t find(uint32_t parent, const char *name) {
    for (uint32_t number = SLOT + 1u; number < NODES; number++) {
        if (nodes[number].kind != NODE_FREE && nodes[number].parent == parent && strcmp(nodes[number].name, name) == 0) return number;
    }
    return 0;
}

static uint32_t child_of(uint32_t parent) {
    uint32_t number = SLOT + 1u;
    while (number < NODES && (nodes[number].kind == NODE_FREE || nodes[number].parent != parent)) number++;
    return number < NODES ? number : 0;
}

static uint32_t add(uint32_t parent, const char *name, node_kind kind, core_str_t bytes) {
    uint32_t number = SLOT + 1u;
    while (number < NODES && nodes[number].kind != NODE_FREE) number++;
    require(number < NODES && strlen(name) < NAME_ROOM && bytes.len <= TREEPUTKIT_TEXT_ROOM);
    nodes[number] = (node){.kind = kind, .parent = parent, .length = bytes.len};
    memcpy(nodes[number].name, name, strlen(name));
    if (bytes.len != 0) memcpy(nodes[number].bytes, bytes.ptr, bytes.len);
    return number;
}

static uint32_t folder_at(int handle) {
    const uint32_t number = (uint32_t)(handle - HANDLES);
    require(handle >= HANDLES && number < NODES && nodes[number].kind == NODE_FOLDER && nodes[number].opened != 0);
    return number;
}

static uint32_t find_at(const treeput_place *place) {
    require(place->name[0] != '\0' && strchr(place->name, '/') == NULL);
    require(strcmp(place->name, ".") != 0 && strcmp(place->name, "..") != 0);
    return find(folder_at(place->above), place->name);
}

static int fuzz_open(void *context, const treeput_place *place) {
    const uint32_t number = find_at(place);
    (void)context;
    if (fails()) return -world.error;
    if (number == 0) return -ENOENT;
    if (nodes[number].kind != NODE_FOLDER) return nodes[number].kind == NODE_LINK ? -ELOOP : -ENOTDIR;
    nodes[number].opened++;
    return HANDLES + (int)number;
}

static void fuzz_close(void *context, int handle) {
    (void)context;
    nodes[folder_at(handle)].opened--;
}

static int fuzz_add(const treeput_place *place, node_kind kind, core_str_t bytes) {
    const uint32_t number = find_at(place);
    if (fails()) return -world.error;
    if (number != 0) return -EEXIST;
    (void)add(folder_at(place->above), place->name, kind, bytes);
    return 0;
}

static int fuzz_make(void *context, const treeput_place *place) {
    (void)context;
    return fuzz_add(place, NODE_FOLDER, (core_str_t){NULL, 0});
}

static int fuzz_write(void *context, const treeput_place *place, core_str_t bytes, bool executable) {
    (void)context;
    require(place->above == HANDLES + SLOT);
    return fuzz_add(place, executable ? NODE_PROGRAM : NODE_PLAIN, bytes);
}

static int fuzz_link(void *context, const treeput_place *place, const char *target) {
    (void)context;
    require(place->above == HANDLES + SLOT);
    return fuzz_add(place, NODE_LINK, core_str_from_cstr(target));
}

static int clash(const node *from, uint32_t target) {
    if (target == 0) return 0;
    if (from->kind != NODE_FOLDER) return nodes[target].kind == NODE_FOLDER ? -EISDIR : 0;
    if (nodes[target].kind != NODE_FOLDER) return -ENOTDIR;
    return child_of(target) != 0 ? -ENOTEMPTY : 0;
}

static int fuzz_move(void *context, const treeput_place *place, const treeput_place *target) {
    const uint32_t from = find_at(place);
    const uint32_t old = find_at(target);
    int answer;
    (void)context;
    if (fails()) return -world.error;
    if (from == 0) return -ENOENT;
    answer = clash(&nodes[from], old);
    if (answer != 0) return answer;
    if (old != 0) nodes[old].kind = NODE_FREE;
    nodes[from].parent = folder_at(target->above);
    memset(nodes[from].name, 0, NAME_ROOM);
    require(strlen(target->name) < NAME_ROOM);
    memcpy(nodes[from].name, target->name, strlen(target->name));
    return 0;
}

static int fuzz_remove(void *context, const treeput_place *place, bool is_folder) {
    const uint32_t number = find_at(place);
    (void)context;
    if (fails()) return -world.error;
    if (number == 0) return -ENOENT;
    if (is_folder != (nodes[number].kind == NODE_FOLDER)) return is_folder ? -ENOTDIR : -EISDIR;
    if (is_folder && child_of(number) != 0) return -ENOTEMPTY;
    require(nodes[number].opened == 0);
    nodes[number].kind = NODE_FREE;
    return 0;
}

static int fuzz_allow(void *context, const treeput_place *place) {
    (void)context;
    return find_at(place) == 0 || fails() ? -ENOENT : 0;
}

static int64_t fuzz_read(void *context, const treeput_place *place, char *bytes, size_t capacity) {
    const uint32_t number = find_at(place);
    const size_t length = nodes[number].length < capacity ? nodes[number].length : capacity;
    (void)context;
    if (fails()) return -world.error;
    if (number == 0) return -ENOENT;
    memcpy(bytes, nodes[number].bytes, length);
    return (int64_t)length;
}

static int64_t fuzz_list(void *context, int handle, char *names, size_t capacity) {
    const uint32_t parent = folder_at(handle);
    size_t used = 0;
    uint32_t listed = 0;
    (void)context;
    if (fails()) return -world.error;
    for (uint32_t number = SLOT + 1u; number < NODES && listed < LISTED; number++) {
        const size_t length = strlen(nodes[number].name) + 1u;
        if (nodes[number].kind == NODE_FREE || nodes[number].parent != parent) continue;
        require(length <= capacity - used);
        memcpy(names + used, nodes[number].name, length);
        used += length;
        listed++;
    }
    return (int64_t)used;
}

static bool lay_repository(void *context, const treeput_place *place, const treerows_entry *entry) {
    const core_str_t commit = {(const char *)entry->row->content, 1};
    uint32_t number = find_at(place);
    (void)context;
    if (world.faulty && world.stays && world.calls_left == 0) return false;
    if (number == 0) number = add(folder_at(place->above), place->name, NODE_FOLDER, (core_str_t){NULL, 0});
    if (nodes[number].kind != NODE_FOLDER) {
        require(world.damaged);
        world.refused = true;
        return false;
    }
    if (find(number, "commit") != 0) nodes[find(number, "commit")].kind = NODE_FREE;
    (void)add(number, "commit", NODE_PLAIN, commit);
    return true;
}

static uint32_t find_path(core_str_t path) {
    uint32_t number = find(SLOT, "tree");
    core_str_t rest = path;
    while (rest.len != 0 && number != 0) {
        char name[NAME_ROOM] = {0};
        core_str_t head;
        (void)core_str_split_once(rest, core_str_from_cstr("/"), &head, &rest);
        memcpy(name, head.ptr, head.len);
        number = find(number, name);
    }
    return number;
}

static bool row_is(const treerows_row *row, uint32_t number) {
    static const node_kind kinds[] = {NODE_FREE, NODE_PLAIN, NODE_PROGRAM, NODE_LINK, NODE_FOLDER};
    core_str_t bytes = {(const char *)row->content, 1};
    uint32_t place = number;
    if (number == 0 || nodes[number].kind != kinds[row->mode]) return false;
    if (row->mode == TREEROWS_REPOSITORY) place = find(number, "commit");
    if (row->mode != TREEROWS_REPOSITORY && !treeputkit_bytes(NULL, row, &bytes)) return false;
    return place != 0 && core_str_eq(bytes, (core_str_t){nodes[place].bytes, nodes[place].length});
}

static bool tree_is(const treeputkit_tree *tree) {
    uint32_t wanted = FIXED_NODES + treeputkit_entries(tree) + (find(SLOT, "new") != 0 ? 1u : 0u);
    uint32_t found = 0;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        const treerows_row *row = &tree->rows[number];
        if (row->mode != TREEROWS_GONE && !row_is(row, find_path(treeputkit_path(number)))) return false;
        wanted += row->mode == TREEROWS_REPOSITORY ? 1u : 0u;
    }
    for (uint32_t number = SLOT; number < NODES; number++) found += nodes[number].kind != NODE_FREE ? 1u : 0u;
    return found == wanted;
}

static void remove_all(uint32_t top) {
    uint32_t number = top;
    while (nodes[top].kind != NODE_FREE) {
        const uint32_t child = child_of(number);
        if (child == 0) nodes[number].kind = NODE_FREE;
        number = child != 0 ? child : nodes[number].parent;
    }
}

static void damage(void) {
    static const node_kind kinds[] = {NODE_FOLDER, NODE_PLAIN, NODE_LINK};
    const core_str_t path = treeputkit_path(next() % TREEPUTKIT_PATHS);
    const uint32_t number = find_path(path);
    const uint32_t parent = number == 0 ? find(SLOT, "tree") : nodes[number].parent;
    const uint8_t choice = next();
    char name[NAME_ROOM] = "0";
    world.damaged = true;
    if (parent == 0) return;
    if (number != 0) {
        memcpy(name, nodes[number].name, sizeof name);
        remove_all(number);
    }
    if (choice % 4u == 3u || find(parent, name) != 0) return;
    (void)add(parent, name, kinds[choice % 4u], core_str_from_cstr(".."));
    if (choice % 4u == 0) (void)add(add(find(parent, name), "0", NODE_FOLDER, core_str_from_cstr("")), "1", NODE_PLAIN, core_str_from_cstr(""));
}

static void damage_note(void) {
    const uint32_t note = find(SLOT, "note");
    if (note == 0) return;
    if (nodes[note].length != 0) nodes[note].bytes[next() % nodes[note].length] ^= 1;
    if (next() % 2u == 0) nodes[note].length = next() % TREEPUT_NOTE_BYTES;
    if (next() % 4u != 3u) return;
    remove_all(note);
    (void)add(add(SLOT, "note", NODE_FOLDER, core_str_from_cstr("")), "0", NODE_PLAIN, core_str_from_cstr(""));
}

static void plan_fault(uint8_t choice) {
    static const int errors[ERRORS] = {EIO, ENOSPC, EACCES, EMFILE};
    world.faulty = choice % 4u >= 2u;
    world.stays = choice % 4u == 3u;
    world.error = errors[choice / 4u % ERRORS];
    world.calls_left = world.faulty ? next() : 0;
}

static bool may_answer(treeput_rc result, bool planned) {
    if (result == TREEPUT_OK) return true;
    return planned ? result != TREEPUT_ARGUMENT : world.refused && result == TREEPUT_NOT_GIVEN;
}

static void run(void) {
    const uint32_t fresh = 1u - world.current;
    const uint8_t choice = next();
    const treerows_view *held = choice % 8u == 0 ? NULL : &versions[choice % 8u == 1u ? fresh : world.current].view;
    treeput_rc result;
    bool planned;
    simrng_t random;
    simrng_seed(&random, next());
    trees[fresh] = trees[world.current];
    treeputkit_change(&trees[fresh], &random, next() % CHANGES);
    treeputkit_make(&trees[fresh], &versions[fresh]);
    plan_fault(next());
    planned = world.faulty;
    world.refused = false;
    result = treeput_to(&folder, held, &versions[fresh].view);
    require(may_answer(result, planned));
    for (uint32_t number = SLOT + 1u; number < NODES; number++) require(nodes[number].kind == NODE_FREE || nodes[number].opened == 0);
    world.faulty = false;
    if (result != TREEPUT_OK) return;
    world.damaged = world.damaged && !folder.report.anew;
    require(world.damaged || tree_is(&trees[fresh]));
    world.current = fresh;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const treeput_sys sys = {fuzz_open, fuzz_close, fuzz_make, fuzz_write, fuzz_link, fuzz_move, fuzz_remove, fuzz_allow, fuzz_read, fuzz_list};
    const treeput_config config = {&sys, NULL, {NULL, treeputkit_bytes, lay_repository}, 1, HANDLES + SLOT};
    world = (fuzz_world){.data = data, .size = size};
    memset(nodes, 0, sizeof nodes);
    memset(trees, 0, sizeof trees);
    treeputkit_make(&trees[0], &versions[0]);
    nodes[SLOT] = (node){.kind = NODE_FOLDER, .opened = 1};
    require(treeput_init(&folder, &config));
    for (uint32_t round = 0; round < ROUNDS && world.used < world.size; round++) {
        const uint8_t action = next() % ACTIONS;
        if (action == 0) damage();
        if (action == 1) damage_note();
        if (action > 1) run();
    }
    return 0;
}
