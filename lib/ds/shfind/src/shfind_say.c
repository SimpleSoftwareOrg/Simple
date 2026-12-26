#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { TEN = 10 };

static const char *const g_reasons[] = {[SHFIND_FOUND] = "",
    [SHFIND_MISSING] = "No such file or directory",
    [SHFIND_NO_FOLDER] = "Not a directory",
    [SHFIND_IS_FOLDER] = "Is a directory",
    [SHFIND_OUTSIDE] = ""};

static const char g_grep_help[] = "grep [OPTIONS] PATTERN [FILE...]    searches the tree of the workspace, in memory\n"
                                  "  -E  -F  -i  -w  -x  -v  -e PATTERN    how to match; several -e are \"or\"\n"
                                  "  -n  -h  -H  -o  -c  -l  -L  -q  -s  -m NUMBER    what to print\n"
                                  "  -A NUMBER  -B NUMBER  -C NUMBER    lines behind, before, around\n"
                                  "  -r  -R  --include GLOB  --exclude GLOB  --exclude-dir GLOB    whole folders\n"
                                  "Files come in the byte order of their names, folder by folder.\n"
                                  "Every other option is answered by the real program.\n";

static const char g_ripgrep_help[] = "rg [OPTIONS] PATTERN [PATH...]    searches the tree of the workspace, in memory\n"
                                     "rg --files [PATH...]    names the files that would be searched\n"
                                     "  -F  -i  -w  -e PATTERN    how to match; several -e are \"or\"\n"
                                     "  -n  -c  -l  -A NUMBER  -B NUMBER  -C NUMBER    what to print\n"
                                     "  -g GLOB  -t c|py|md|sh    which files\n"
                                     "Files come sorted by path, as with --sort path. Hidden and binary files are left out.\n"
                                     ".gitignore is not read: every file of the tree belongs to the version.\n"
                                     "Every other option is answered by the real program.\n";

bool shfind_has(const shfind_run *run, uint32_t flags) {
    return (run->options.flags & flags) != 0;
}

void shfind_spend(shfind_run *run, size_t bytes) {
    run->left -= bytes < run->left ? bytes : run->left;
}

void shfind_put(shfind_run *run, core_str_t text) {
    if (run->pieces == SHFIND_PIECES) {
        run->not_ours = true;
        return;
    }
    run->queue[run->pieces] = text;
    run->pieces++;
}

void shfind_put_word(shfind_run *run, const char *text) {
    shfind_put(run, core_str_from_cstr(text));
}

void shfind_put_number(shfind_run *run, uint64_t number) {
    size_t place = sizeof run->scratch;
    do {
        place--;
        run->scratch[place] = "0123456789"[number % TEN];
        number /= TEN;
    } while (number != 0);
    shfind_put(run, (core_str_t){run->scratch + place, sizeof run->scratch - place});
}

void shfind_complain(shfind_run *run, shfind_found found) {
    run->failed = true;
    if (found == SHFIND_OUTSIDE) run->not_ours = true;
    if (shfind_has(run, SHFIND_SILENT)) return;
    run->to_errors = true;
    shfind_put_word(run, run->ripgrep ? "rg: " : "grep: ");
    shfind_put(run, run->name);
    if (run->ripgrep) {
        shfind_put_word(run, ": IO error for operation on ");
        shfind_put(run, run->name);
    }
    shfind_put_word(run, ": ");
    shfind_put_word(run, g_reasons[found]);
    if (run->ripgrep) shfind_put_word(run, found == SHFIND_MISSING ? " (os error 2)" : " (os error 20)");
    shfind_put_word(run, "\n");
}

void shfind_help_step(shfind_run *run) {
    shfind_put_word(run, run->ripgrep ? g_ripgrep_help : g_grep_help);
    run->finished = true;
    run->exit_code = 0;
}
