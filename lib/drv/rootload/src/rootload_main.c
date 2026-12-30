#include <stddef.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { MAIN_LINE_BYTES = ROOTLOAD_SENTENCE_BYTES + 64, FLAG_WORDS = 2 };

static rootload loaded;
static rootapp seated;
static char line_bytes[MAIN_LINE_BYTES];

static void write_line(int into, const core_buf_t *line) {
    core_str_t text = core_buf_str(line);
    ssize_t wrote = write(into, text.ptr, text.len);
    (void)wrote;
}

static void complain(const char *program, const char *sentence) {
    core_buf_t line;
    if (!core_buf_init(&line, line_bytes, sizeof line_bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr(program));
    core_buf_put_str(&line, core_str_from_cstr(": "));
    core_buf_put_str(&line, core_str_from_cstr(sentence));
    core_buf_put_char(&line, '\n');
    write_line(STDERR_FILENO, &line);
}

static int32_t refuse(const char *program, const char *sentence, int32_t code) {
    complain(program, sentence);
    return code;
}

static void say_loaded(const char *program) {
    core_buf_t line;
    if (!core_buf_init(&line, line_bytes, sizeof line_bytes)) return;
    core_buf_put_str(&line, core_str_from_cstr(program));
    core_buf_put_str(&line, core_str_from_cstr(": order "));
    core_buf_put_u64(&line, loaded.order.number);
    core_buf_put_str(&line, core_str_from_cstr(", application "));
    core_buf_put_str(&line, core_str_from_cstr(loaded.label));
    core_buf_put_char(&line, '\n');
    write_line(STDOUT_FILENO, &line);
}

static bool memory_closed(void) {
    return prctl(PR_SET_DUMPABLE, 0UL, 0UL, 0UL, 0UL) == 0;
}

static const char *take_folder(int32_t *count, char **words) {
    for (int32_t index = 1; index + 1 < *count; index++) {
        const char *folder = words[index + 1];
        if (!core_str_eq(core_str_from_cstr(words[index]), core_str_from_cstr("--app-dir"))) continue;
        for (int32_t next = index + FLAG_WORDS; next < *count; next++) words[next - FLAG_WORDS] = words[next];
        *count -= FLAG_WORDS;
        return folder;
    }
    return NULL;
}

rootapp_host rootload_given(const rootload *load, const rootload_host *host) {
    return (rootapp_host){.room = host->room, .page_room = host->page_room, .page_room_bytes = host->page_room_bytes,
                          .digits = load->label + ROOTLOAD_LABEL_START, .local_allowed = host->local_allowed};
}

static bool seat_loaded(const rootload_host *host) {
    const rootapp_host given = rootload_given(&loaded, host);
    rootapp_state state = rootapp_begin(&seated, loaded.exported, &given);
    while (state == ROOTAPP_GOING) state = rootapp_turn(&seated);
    return state == ROOTAPP_READY;
}

int32_t rootload_main(const rootload_host *host, int32_t count, char **words) {
    rootload_place place = {.own_allowed = host->own_folder_allowed};
    if (!memory_closed()) complain(host->program, "the system can still write this server's memory to a core file");
    place.folder = take_folder(&count, words);
    if (place.folder == NULL) return refuse(host->program, "--app-dir FOLDER is missing, usage: serve --app-dir FOLDER --dir D --port P", ROOT_EXIT_USAGE);
    if (!rootload_ordered(&loaded, &place)) return refuse(host->program, loaded.sentence, loaded.may_pass ? ROOT_EXIT_AGAIN : ROOT_EXIT_FAILED);
    if (!seat_loaded(host)) return refuse(host->program, seated.sentence, ROOT_EXIT_FAILED);
    say_loaded(host->program);
    return root_main(&seated.config, count, words);
}
