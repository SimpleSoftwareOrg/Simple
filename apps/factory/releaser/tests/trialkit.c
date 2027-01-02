#include "apps/factory/releaser/tests/trialkit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/starter/starter.h"
#include "tools/testtime/until.h"

enum { PATH_ROOM = 256, ENV_ROOM = 288, NOTHING_RUN = 127, SCRIPT_MODE = 0700, SAID = 4000, BASE_MOST = 68 };

extern char *mkdtemp(char *template_name);
extern char **environ;

static const char starter_name[] = "starter";
static starter trialkit_machine;
static char trialkit_said[SAID];

bool trialkit_is_starter(char *const *words) {
    const size_t length = strlen(words[0]);
    const size_t tail = sizeof starter_name - 1u;
    return length >= tail && strcmp(words[0] + length - tail, starter_name) == 0;
}

int32_t trialkit_starter(int32_t count, char **words) {
    return starter_main(&trialkit_machine, count, words, environ);
}

static bool put_script(const char *folder, const trialkit_script *script) {
    static char path[PATH_ROOM];
    FILE *file;
    bool good;
    (void)snprintf(path, sizeof path, "%s/%s", folder, script->name);
    file = fopen(path, "wb");
    if (file == NULL) return false;
    good = fwrite(script->bytes, 1, *script->length, file) == *script->length;
    return fclose(file) == 0 && good && chmod(path, SCRIPT_MODE) == 0;
}

static void remove_folder(const char *folder) {
    const int32_t child = fork();
    if (child == 0) {
        (void)execl("/bin/rm", "rm", "-rf", folder, (char *)NULL);
        _exit(NOTHING_RUN);
    }
    if (child > 0) (void)waitpid(child, NULL, 0);
}

static void become_trial(const char *folder, const trialkit_trial *trial, const trialkit_part *part, const char *self) {
    static char path[PATH_ROOM];
    static char place[PATH_ROOM];
    static char helper[ENV_ROOM];
    (void)snprintf(place, sizeof place, "TMPDIR=%s", folder);
    (void)snprintf(helper, sizeof helper, "TESTTIME_UNTIL=%s/until.sh", folder);
    (void)snprintf(path, sizeof path, "%s/said", folder);
    if (freopen(path, "wb", stdout) == NULL || dup2(STDOUT_FILENO, STDERR_FILENO) < 0) _exit(NOTHING_RUN);
    (void)snprintf(path, sizeof path, "%s/%s", folder, trial->trial.name);
    (void)execl("/usr/bin/env", "env", place, helper, "bash", path, self, part->words[0], part->words[1], part->words[2], (char *)NULL);
    _exit(NOTHING_RUN);
}

static bool run_trial(const char *folder, const trialkit_trial *trial, const trialkit_part *part) {
    static char self[PATH_ROOM];
    int32_t status = -1;
    int32_t child;
    (void)snprintf(self, sizeof self, "/proc/%ld/exe", (long)getpid());
    child = fork();
    if (child == 0) become_trial(folder, trial, part, self);
    return child > 0 && waitpid(child, &status, 0) == child && status == 0;
}

static const char *read_end(const char *folder) {
    static char path[PATH_ROOM];
    size_t used = 0;
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/said", folder);
    file = fopen(path, "rb");
    if (file == NULL) return "the trial did not begin";
    if (fseek(file, 1 - SAID, SEEK_END) != 0) rewind(file);
    used = fread(trialkit_said, 1, sizeof trialkit_said - 1u, file);
    trialkit_said[used] = '\0';
    (void)fclose(file);
    return trialkit_said;
}

static bool put_scripts(const char *folder, const trialkit_trial *trial) {
    const trialkit_script helper = {"until.sh", testtime_until_script, &testtime_until_script_len};
    static char tests[PATH_ROOM];
    (void)snprintf(tests, sizeof tests, "%s/tests", folder);
    return mkdir(tests, SCRIPT_MODE) == 0 && put_script(folder, &helper) && put_script(folder, &trial->program)
        && put_script(folder, &trial->trial);
}

static void tell_failure(const char *folder, const trialkit_trial *trial, const trialkit_part *part, const char *said) {
    struct statvfs room = {0};
    const char *more = part->words[1] == NULL ? "" : part->words[1];
    (void)statvfs(folder, &room);
    (void)fprintf(stderr, "%s %s %s, free blocks %lu, free files %lu:\n%s\n", trial->trial.name, part->words[0], more,
                  (unsigned long)room.f_bavail, (unsigned long)room.f_favail, said);
}

const char *trialkit_run(const trialkit_trial *trial, const trialkit_part *part) {
    const char *base = getenv("TMPDIR");
    static char folder[PATH_ROOM];
    const char *said = "ok";
    if (base == NULL || strlen(base) > BASE_MOST) base = "/tmp";
    (void)snprintf(folder, sizeof folder, "%s/t-XXXXXX", base);
    if (mkdtemp(folder) == NULL || !put_scripts(folder, trial)) return "the scripts cannot be written";
    if (!run_trial(folder, trial, part)) {
        said = read_end(folder);
        tell_failure(folder, trial, part, said);
    }
    remove_folder(folder);
    return said;
}
