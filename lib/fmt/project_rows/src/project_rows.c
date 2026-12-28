#include "lib/fmt/project_rows/project_rows.h"

#include <string.h>

enum { PROJECT_ROWS_DECIMAL = 10, PROJECT_ROWS_DIGITS = 10 };

const char *const project_rows_programs[PROJECT_ROWS_OWN] = {
    [PROJECT_ROWS_DOCKER] = "docker",
    [PROJECT_ROWS_DOCKER_SECOND] = "docker-2",
    [PROJECT_ROWS_HARVEST] = "docker-harvest",
    [PROJECT_ROWS_HARVEST_AGAIN] = "docker-harvest-again",
    [PROJECT_ROWS_CLONE] = "git-clone",
    [PROJECT_ROWS_GATE] = "git-gate",
    [PROJECT_ROWS_ISSUE] = "gh-issue",
    [PROJECT_ROWS_ISSUES] = "gh-issues",
    [PROJECT_ROWS_REF] = "git-remote-ref",
    [PROJECT_ROWS_PUSH] = "git-push",
    [PROJECT_ROWS_FETCH] = "git-fetch",
    [PROJECT_ROWS_FIND] = "gh-pull-find",
    [PROJECT_ROWS_MAKE] = "gh-pull-make",
    [PROJECT_ROWS_PULL] = "gh-pull",
    [PROJECT_ROWS_DOCKER_THIRD] = "docker-3",
    [PROJECT_ROWS_DOCKER_FOURTH] = "docker-4",
};

static const char project_rows_mark[] = "-p";
static const char project_rows_digits[] = "0123456789";

bool project_rows_own_name(const char *program) {
    for (size_t index = 0; index < PROJECT_ROWS_OWN; index++) {
        if (strcmp(project_rows_programs[index], program) == 0) return true;
    }
    return false;
}

static size_t put_number(uint32_t number, char *into) {
    char turned[PROJECT_ROWS_DIGITS];
    size_t count = 0;
    for (uint32_t rest = number; rest != 0u; rest /= PROJECT_ROWS_DECIMAL) {
        turned[count] = project_rows_digits[rest % PROJECT_ROWS_DECIMAL];
        count++;
    }
    for (size_t index = 0; index < count; index++) into[index] = turned[count - 1u - index];
    return count;
}

static size_t put_mark(uint32_t project, char *into) {
    size_t mark = sizeof project_rows_mark - 1u;
    memcpy(into, project_rows_mark, mark);
    return mark + put_number(project, into + mark);
}

static bool put_name(const char *name, uint32_t project, char *into, size_t room) {
    char mark[sizeof project_rows_mark + PROJECT_ROWS_DIGITS] = {0};
    size_t len = strlen(name);
    size_t more = project > PROJECT_ROWS_FIRST ? put_mark(project, mark) : 0u;
    if (project < PROJECT_ROWS_FIRST || len + more >= room) return false;
    memcpy(into, name, len);
    memcpy(into + len, mark, more);
    into[len + more] = 0;
    return true;
}

bool project_rows_place(const char *folder, uint32_t project, char *into, size_t room) {
    return put_name(folder, project, into, room);
}

bool project_rows_name(const char *program, uint32_t project, char *into, size_t room) {
    bool shared = project > PROJECT_ROWS_FIRST && !project_rows_own_name(program);
    return put_name(program, shared ? PROJECT_ROWS_FIRST : project, into, room);
}
