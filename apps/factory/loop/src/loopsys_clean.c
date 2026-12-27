#include <stddef.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopsys_parts.h"

extern char *realpath(const char *path, char *into);

bool loopsys_real(void *context, core_str_t path, core_buf_t *into) {
    loopsys *system = context;
    if (!looptext_copy(system->path, sizeof system->path, path)) return false;
    looptext_put(into, realpath(system->path, system->other) != NULL ? system->other : system->path);
    return !core_buf_overflow(into);
}

static bool loopsys_opened(loopsys *system, const loopworld_output *output) {
    char text[LOOPSYS_NAME_BYTES];
    core_buf_t name;
    core_buf_t path;
    (void)core_buf_init(&name, text, sizeof text);
    core_buf_put_char(&name, '/');
    core_buf_put_u64(&name, (uint64_t)output->run);
    looptext_put(&name, "/buck-out");
    if (!looptext_copy(system->path, sizeof system->path, output->runs) || realpath(system->path, system->other) == NULL) return true;
    (void)core_buf_init(&path, system->path, sizeof system->path);
    looptext_put(&path, system->other);
    core_buf_put_str(&path, core_buf_str(&name));
    return core_buf_overflow(&path) || looptree_opened(core_buf_str(&path));
}

loopworld_tree loopsys_look(void *context, const loopworld_output *output) {
    loopsys *system = context;
    const loopworld_tree found = looptree_look(&system->tree, output);
    return found == LOOPWORLD_PLAIN && loopsys_opened(system, output) ? LOOPWORLD_USED : found;
}

loopworld_tree loopsys_clear(void *context, const loopworld_output *output, uint64_t *bytes) {
    loopsys *system = context;
    return looptree_clear(&system->tree, output, bytes);
}
