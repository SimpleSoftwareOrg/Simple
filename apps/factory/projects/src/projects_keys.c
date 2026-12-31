#include <string.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/list_rows/list_rows.h"
#include "lib/base/core/narrow.h"
#include "apps/factory/projects/src/projects_inner.h"

enum { PROJECTS_HEX = 64, PROJECTS_DECIMAL = 10, PROJECTS_NUMBER_DIGITS = 3 };

static const char projects_digits[] = "0123456789";
static const char projects_hex[] = "0123456789abcdef";
static const char projects_plain[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";
static const char projects_large[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char projects_small[] = "abcdefghijklmnopqrstuvwxyz";
static const char projects_image_first[] = "abcdefghijklmnopqrstuvwxyz0123456789";
static const char projects_image_letters[] = "abcdefghijklmnopqrstuvwxyz0123456789._-/";
static const char projects_digest[] = "@sha256:";

static bool part_ok(const char *text, size_t len) {
    return len > 0u && text[0] != '-' && text[0] != '.' && strspn(text, projects_plain) >= len;
}

static bool name_ok(const char *text) {
    return part_ok(text, strlen(text));
}

static bool repository_ok(const char *text) {
    const char *slash = strchr(text, '/');
    if (slash == NULL || strchr(slash + 1, '/') != NULL) return false;
    return part_ok(text, (size_t)(slash - text)) && part_ok(slash + 1, strlen(slash + 1));
}

static bool branch_ok(const char *text) {
    size_t len = strlen(text);
    size_t begin = 0;
    for (size_t index = 0; index <= len; index++) {
        if (index < len && text[index] != '/') continue;
        if (!part_ok(text + begin, index - begin)) return false;
        begin = index + 1u;
    }
    return strstr(text, "..") == NULL && text[len - 1u] != '.';
}

static bool image_ok(const char *text) {
    const char *digest = strstr(text, projects_digest);
    size_t head = sizeof projects_digest - 1u;
    if (digest == NULL || strspn(text, projects_image_first) == 0u) return false;
    if (strspn(text, projects_image_letters) != (size_t)(digest - text)) return false;
    return strlen(digest + head) == PROJECTS_HEX && strspn(digest + head, projects_hex) == PROJECTS_HEX;
}

static bool checks_ok(const char *text) {
    char path[PROJECTS_PATH_MOST + 2] = "/";
    size_t len = strlen(text);
    if (len == 0u || len >= PROJECTS_PATH_MOST) return false;
    memcpy(path + 1, text, len + 1u);
    return clone_rows_path_ok(path);
}

static const projects_word starts_words[] = {
    {"nobody", PROJECT_STARTS_NOBODY}, {"script", PROJECT_STARTS_SCRIPT}, {"items", PROJECT_STARTS_ITEMS}, {NULL, 0}};
static const projects_word release_words[] = {
    {"none", PROJECT_RELEASE_NONE}, {"club", PROJECT_RELEASE_CLUB}, {"factory", PROJECT_RELEASE_FACTORY}, {NULL, 0}};
static const projects_word state_words[] = {{"open", PROJECT_OPEN}, {"closed", PROJECT_CLOSED}, {NULL, 0}};

const projects_key projects_keys[PROJECTS_KEYS] = {
    [PROJECTS_KEY_NUMBER] = {.name = "project", .rule = "project must be a number from 1 to 999", .needed = true},
    [PROJECTS_NAME] = {.name = "name", .rule = "name must be 1 to 48 letters, digits, ., _ and -, and begin with a letter, a digit or _",
                       .sound = name_ok, .place = offsetof(projects_row, name), .room = PROJECT_NAME_MOST, .needed = true},
    [PROJECTS_REPOSITORY] = {.name = "repository", .rule = "repository must be OWNER/NAME", .sound = repository_ok,
                             .place = offsetof(projects_row, repository), .room = PROJECT_REPOSITORY_MOST, .needed = true},
    [PROJECTS_BRANCH] = {.name = "branch", .rule = "branch must be the plain name of a branch, at most 100 bytes",
                         .sound = branch_ok, .place = offsetof(projects_row, branch), .room = PROJECT_BRANCH_MOST,
                         .needed = true},
    [PROJECTS_LABEL] = {.name = "label", .rule = "label must be 1 to 48 letters, digits, _ and -, and must not begin with -",
                        .sound = list_rows_label_ok, .place = offsetof(projects_row, label), .room = PROJECT_LABEL_MOST,
                        .needed = true},
    [PROJECTS_IMAGE] = {.name = "image", .rule = "image must be NAME@sha256: and 64 hex digits, at most 256 bytes, and begin with a small letter or a digit",
                        .sound = image_ok, .place = offsetof(projects_row, image), .room = PROJECTS_IMAGE_MOST,
                        .needed = true},
    [PROJECTS_CHECKS] = {.name = "checks", .rule = "checks must be the path of a file inside the repository",
                         .sound = checks_ok, .place = offsetof(projects_row, checks), .room = PROJECTS_PATH_MOST,
                         .needed = true},
    [PROJECTS_STARTS] = {.name = "starts", .rule = "starts must be nobody, script or items", .words = starts_words,
                         .place = offsetof(projects_row, starts), .needed = true},
    [PROJECTS_RELEASE] = {.name = "release", .rule = "release must be none, club or factory", .words = release_words,
                          .place = offsetof(projects_row, release), .needed = true},
    [PROJECTS_STATE] = {.name = "state", .rule = "state must be open or closed", .words = state_words,
                        .place = offsetof(projects_row, state)},
    [PROJECTS_GATE_REPOSITORY] = {.name = "gate_repository", .rule = "gate_repository must be OWNER/NAME",
                                  .sound = repository_ok, .place = offsetof(projects_row, gate_repository),
                                  .room = PROJECT_REPOSITORY_MOST},
    [PROJECTS_GATE_BRANCH] = {.name = "gate_branch",
                              .rule = "gate_branch must be the plain name of a branch, at most 100 bytes",
                              .sound = branch_ok, .place = offsetof(projects_row, gate_branch),
                              .room = PROJECT_BRANCH_MOST},
    [PROJECTS_TOOLS] = {.name = "tools", .rule = "tools must be the plain absolute path of a folder, at most 256 bytes",
                        .sound = clone_rows_path_ok, .place = offsetof(projects_row, tools), .room = PROJECTS_PATH_MOST},
    [PROJECTS_PEOPLE] = {.name = "people", .rule = "people must be 1 to 8 GitHub logins with commas between them and no blanks",
                         .sound = brief_rows_people_ok, .place = offsetof(projects_row, people), .room = PROJECTS_PEOPLE_MOST},
};

static uint32_t digit_of(char letter) {
    uint32_t digit = 0;
    while (digit < PROJECTS_DECIMAL && projects_digits[digit] != letter) digit++;
    return digit;
}

static bool put_number(projects_row *row, core_str_t value) {
    uint32_t number = 0;
    if (value.len == 0u || value.len > PROJECTS_NUMBER_DIGITS || value.ptr[0] == '0') return false;
    for (size_t index = 0; index < value.len; index++) {
        uint32_t digit = digit_of(value.ptr[index]);
        if (digit == PROJECTS_DECIMAL) return false;
        number = number * PROJECTS_DECIMAL + digit;
    }
    row->number = number;
    return true;
}

static bool put_word(projects_row *row, const projects_key *key, core_str_t value) {
    for (const projects_word *each = key->words; each->word != NULL; each++) {
        if (!core_str_eq(core_str_from_cstr(each->word), value)) continue;
        ((uint8_t *)row)[key->place] = core_at_most_u8(each->value, UINT8_MAX);
        return true;
    }
    return false;
}

bool projects_put(projects_row *row, const projects_key *key, core_str_t value) {
    char *into = (char *)row + key->place;
    if (key->words != NULL) return put_word(row, key, value);
    if (key->sound == NULL) return put_number(row, value);
    if (value.len == 0u || value.len > key->room || memchr(value.ptr, 0, value.len) != NULL) return false;
    memcpy(into, value.ptr, value.len);
    into[value.len] = 0;
    return key->sound(into);
}

static char small_letter(char letter) {
    size_t place = 0;
    while (place < sizeof projects_large - 1u && projects_large[place] != letter) place++;
    if (place == sizeof projects_large - 1u) return letter;
    return projects_small[place];
}

bool projects_same(const char *first, const char *second) {
    size_t index = 0;
    while (first[index] != 0 && small_letter(first[index]) == small_letter(second[index])) index++;
    return small_letter(first[index]) == small_letter(second[index]);
}
