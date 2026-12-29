#include "apps/factory/loop/clean/loopclean.h"

#include <stddef.h>

#include "apps/factory/loop/read/looptext.h"

static bool loopclean_real(loopclean *clean, core_str_t path, char *into) {
    core_buf_t place;
    (void)core_buf_init(&place, into, LOOPCLEAN_PATH_BYTES);
    return clean->world->ops->real(clean->world->context, path, &place) && !core_buf_overflow(&place);
}

static bool loopclean_name(loopclean *clean, const loopclean_asked *asked) {
    core_buf_t folder;
    core_buf_t said;
    (void)core_buf_init(&said, clean->said, sizeof clean->said);
    looptext_put(&said, "run ");
    core_buf_put_u64(&said, (uint64_t)asked->run);
    clean->bytes = 0;
    clean->words = "the folder of the runs is not known";
    if (asked->run <= 0 || !loopclean_real(clean, asked->runs, clean->place) || !loopclean_real(clean, asked->factory, clean->top)) return false;
    (void)core_buf_init(&folder, clean->folder, sizeof clean->folder);
    looptext_put(&folder, clean->place);
    core_buf_put_char(&folder, '/');
    core_buf_put_u64(&folder, (uint64_t)asked->run);
    looptext_put(&folder, "/buck-out");
    return !core_buf_overflow(&folder);
}

static loopclean_end loopclean_end_of(loopclean *clean, loopworld_tree tree) {
    switch (tree) {
        case LOOPWORLD_NOTHING: clean->words = "nothing there"; return LOOPCLEAN_DONE;
        case LOOPWORLD_REFUSED: clean->words = "refused: a link or no plain folder"; return LOOPCLEAN_DONE;
        case LOOPWORLD_TAKEN: clean->words = "taken away"; return LOOPCLEAN_DONE;
        case LOOPWORLD_BROKEN: clean->words = "the build output cannot be cleared"; return LOOPCLEAN_BROKEN;
        case LOOPWORLD_GOES: return LOOPCLEAN_GOES;
        default: return LOOPCLEAN_LATER;
    }
}

static loopclean_end loopclean_go_on(loopclean *clean, const loopworld_output *output) {
    const loopworld_tree tree = clean->world->ops->clear(clean->world->context, output, &clean->bytes);
    clean->clearing = tree == LOOPWORLD_GOES ? output->run : 0;
    return loopclean_end_of(clean, tree);
}

void loopclean_leave(loopclean *clean) {
    if (clean->clearing != 0) clean->world->ops->leave(clean->world->context);
    clean->clearing = 0;
}

loopclean_end loopclean_run(loopclean *clean, const loopclean_asked *asked) {
    const loopworld *world = clean->world;
    const loopworld_output output = {asked->runs, asked->run};
    loopworld_tree tree;
    if (asked->runs.len == 0 || asked->docker.len == 0) {
        clean->words = asked->runs.len == 0 ? "the settings do not name the runs" : "the settings do not name docker";
        clean->said[0] = '\0';
        return LOOPCLEAN_BROKEN;
    }
    if (!loopclean_name(clean, asked)) return LOOPCLEAN_BROKEN;
    if (clean->clearing == asked->run) return loopclean_go_on(clean, &output);
    tree = world->ops->look(world->context, &output);
    if (tree == LOOPWORLD_PLAIN && loopclean_mounted(clean, asked)) return LOOPCLEAN_LATER;
    return tree == LOOPWORLD_PLAIN ? loopclean_go_on(clean, &output) : loopclean_end_of(clean, tree);
}
