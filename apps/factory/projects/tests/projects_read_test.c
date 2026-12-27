#include <string.h>

#include "apps/factory/projects/projects.h"
#include "ctest/ctest.h"

enum { TEXT_BYTES = 4096, WHY_BYTES = 256, LONG_BYTES = 300 };

typedef struct bad_line {
    const char *old;
    const char *with;
    const char *why;
} bad_line;

static const char clock_text[] =
    "# the first project\n"
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=factory\n"
    "image=box/clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\nchecks=.github/factory/brief.md\nstarts=nobody\nrelease=none\n"
    "gate_repository=someone/gate\ngate_branch=main\ntools=/srv/tools/clock\n";
static const char kettle_text[] =
    "\nproject=2\nname=Kettle\nrepository=someone/kettle\nbranch=line/next\nlabel=factory-ready\n"
    "image=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\nchecks=doc/brief.md\nstarts=items\nrelease=factory\nstate=closed";

static char text[TEXT_BYTES];
static char why_room[WHY_BYTES];
static projects_list list;

static bool put(size_t *used, const char *bytes, size_t len) {
    if (len >= sizeof text - *used) return false;
    memcpy(text + *used, bytes, len);
    *used += len;
    text[*used] = 0;
    return true;
}

static bool both_with(const char *old, const char *with) {
    static char whole[TEXT_BYTES];
    const char *place;
    size_t used = 0;
    if (!put(&used, clock_text, sizeof clock_text - 1u) || !put(&used, kettle_text, sizeof kettle_text - 1u)) return false;
    memcpy(whole, text, sizeof whole);
    place = strstr(whole, old);
    if (place == NULL) return false;
    used = 0;
    return put(&used, whole, strlen(whole) - strlen(place)) && put(&used, with, strlen(with)) &&
           put(&used, place + strlen(old), strlen(place + strlen(old)));
}

static bool read_bytes(const char *bytes, size_t len) {
    core_buf_t why;
    return core_buf_init(&why, why_room, sizeof why_room) && projects_read((core_str_t){bytes, len}, &list, &why);
}

static bool read_text(const char *bytes) {
    return read_bytes(bytes, strlen(bytes));
}

static void t_two_projects_are_read_whole(ctest_t *test) {
    const projects_row *row;
    CHECK(test, both_with("", ""));
    CHECK(test, read_text(text));
    CHECK_EQ_STR(test, why_room, "");
    CHECK_EQ_U64(test, list.count, 2);
    row = projects_find(&list, 1);
    CHECK_EQ_STR(test, row->name, "Clock");
    CHECK_EQ_STR(test, row->repository, "someone/clock");
    CHECK_EQ_STR(test, row->branch, "main");
    CHECK_EQ_STR(test, row->label, "factory");
    CHECK_EQ_STR(test, row->image, "box/clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    CHECK_EQ_STR(test, row->checks, ".github/factory/brief.md");
    CHECK_EQ_STR(test, row->tools, "/srv/tools/clock");
    CHECK_EQ_STR(test, row->gate_repository, "someone/gate");
    CHECK_EQ_STR(test, row->gate_branch, "main");
}

static void t_the_words_become_the_numbers_of_the_record(ctest_t *test) {
    CHECK(test, both_with("", "") && read_text(text));
    CHECK_EQ_U64(test, projects_find(&list, 1)->state, PROJECT_OPEN);
    CHECK_EQ_U64(test, projects_find(&list, 1)->starts, PROJECT_STARTS_NOBODY);
    CHECK_EQ_U64(test, projects_find(&list, 1)->release, PROJECT_RELEASE_NONE);
    CHECK_EQ_U64(test, projects_find(&list, 2)->state, PROJECT_CLOSED);
    CHECK_EQ_U64(test, projects_find(&list, 2)->starts, PROJECT_STARTS_ITEMS);
    CHECK_EQ_U64(test, projects_find(&list, 2)->release, PROJECT_RELEASE_FACTORY);
    CHECK_EQ_STR(test, projects_find(&list, 2)->gate_repository, "");
    CHECK(test, projects_find(&list, 3) == NULL);
    CHECK(test, both_with("starts=items", "starts=script") && read_text(text));
    CHECK_EQ_U64(test, projects_find(&list, 2)->starts, PROJECT_STARTS_SCRIPT);
    CHECK(test, both_with("release=factory", "release=club") && read_text(text));
    CHECK_EQ_U64(test, projects_find(&list, 2)->release, PROJECT_RELEASE_CLUB);
}

static void refused(ctest_t *test, const bad_line *bad) {
    CHECK(test, both_with(bad->old, bad->with));
    CHECK(test, !read_text(text));
    CHECK_EQ_STR(test, why_room, bad->why);
}

static void t_a_missing_line_is_named_with_its_project(ctest_t *test) {
    static const bad_line lines[] = {
        {"name=Clock\n", "", "factory: projects.conf: project 1 has no line name\n"},
        {"repository=someone/clock\n", "", "factory: projects.conf: project 1 has no line repository\n"},
        {"branch=line/next\n", "", "factory: projects.conf: project 2 has no line branch\n"},
        {"label=factory-ready\n", "", "factory: projects.conf: project 2 has no line label\n"},
        {"image=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n", "", "factory: projects.conf: project 2 has no line image\n"},
        {"checks=doc/brief.md\n", "", "factory: projects.conf: project 2 has no line checks\n"},
        {"starts=items\n", "", "factory: projects.conf: project 2 has no line starts\n"},
        {"release=factory\n", "", "factory: projects.conf: project 2 has no line release\n"},
        {"gate_branch=main\n", "",
         "factory: projects.conf: project 1 must have both gate_repository and gate_branch, or none of them\n"},
        {"gate_repository=someone/gate\n", "",
         "factory: projects.conf: project 1 must have both gate_repository and gate_branch, or none of them\n"},
        {"gate_repository=someone/gate\ngate_branch=main\n", "",
         "factory: projects.conf: project 1 has tools but no gate: the folder is put into the gate of the clone\n"},
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) refused(test, &lines[index]);
}

static void t_a_wrong_value_is_named_with_its_line_and_never_repeated(ctest_t *test) {
    static const char number[] = "factory: projects.conf line 2: project must be a number from 1 to 999\n";
    static const char name[] = "factory: projects.conf line 3: name must be 1 to 48 letters, digits, ., _ and -, "
                               "and begin with a letter, a digit or _\n";
    static const char repository[] = "factory: projects.conf line 4: repository must be OWNER/NAME\n";
    static const char branch[] = "factory: projects.conf line 5: branch must be the plain name of a branch, at most 100 bytes\n";
    static const char image[] =
        "factory: projects.conf line 7: image must be NAME@sha256: and 64 hex digits, at most 256 bytes, and begin with "
        "a small letter or a digit\n";
    static const char checks[] = "factory: projects.conf line 8: checks must be the path of a file inside the repository\n";
    static const bad_line lines[] = {
        {"project=1\n", "project=0\n", number}, {"project=1\n", "project=01\n", number},
        {"project=1\n", "project=1000\n", number}, {"project=1\n", "project=1x\n", number},
        {"project=1\n", "project=\n", number}, {"name=Clock\n", "name=\n", name},
        {"name=Clock\n", "name=The clock\n", name}, {"name=Clock\n", "name=-c\n", name},
        {"name=Clock\n", "name=Clock\r\n", name}, {"=someone/clock\n", "=clock\n", repository},
        {"=someone/clock\n", "=a/b/c\n", repository}, {"=someone/clock\n", "=/clock\n", repository},
        {"=someone/clock\n", "=someone/\n", repository}, {"=someone/clock\n", "=someone/..\n", repository},
        {"=someone/clock\n", "=-u/clock\n", repository}, {"branch=main\n", "branch=-main\n", branch},
        {"branch=main\n", "branch=a..b\n", branch}, {"branch=main\n", "branch=a//b\n", branch},
        {"branch=main\n", "branch=main/\n", branch}, {"branch=main\n", "branch=main.\n", branch},
        {"branch=main\n", "branch=main:x\n", branch}, {"image=box", "image=Box", image},
        {"clock@sha256:0", "clock@sha256:", image}, {"clock@sha256:0", "clock@sha256:A", image},
        {"image=box/clock@", "image=@", image}, {"image=box/clock@sha256:0", "image=box/clock:0", image},
        {"checks=.github", "checks=/.github", checks}, {"checks=.github", "checks=../.github", checks},
        {"brief.md", "brief md", checks}, {"image=box", "image=-box", image}, {"image=box", "image=/box", image},
        {"image=box", "image=.box", image}, {"cdef\nchecks=.github", "cdefx\nchecks=.github", image},
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) refused(test, &lines[index]);
}

static void t_a_wrong_word_or_a_line_out_of_place_is_refused(ctest_t *test) {
    static const bad_line lines[] = {
        {"starts=nobody", "starts=all", "factory: projects.conf line 9: starts must be nobody, script or items\n"},
        {"release=none", "release=", "factory: projects.conf line 10: release must be none, club or factory\n"},
        {"state=closed", "state=gone", "factory: projects.conf line 24: state must be open or closed\n"},
        {"label=factory\n", "label=-f\n",
         "factory: projects.conf line 6: label must be 1 to 48 letters, digits, _ and -, and must not begin with -\n"},
        {"tools=/srv", "tools=srv",
         "factory: projects.conf line 13: tools must be the plain absolute path of a folder, at most 256 bytes\n"},
        {"gate_repository=someone/gate", "gate_repository=gate",
         "factory: projects.conf line 11: gate_repository must be OWNER/NAME\n"},
        {"gate_branch=main", "gate_branch=.x",
         "factory: projects.conf line 12: gate_branch must be the plain name of a branch, at most 100 bytes\n"},
        {"label=factory\n", "colour=red\n", "factory: projects.conf line 6: a name that is not known\n"},
        {"label=factory\n", "label\n", "factory: projects.conf line 6: not NAME=value\n"},
        {"label=factory\n", "name=Watch\n", "factory: projects.conf line 6: a name that this project has already\n"},
        {"project=1\nname=Clock\n", "name=Clock\nproject=1\n",
         "factory: projects.conf line 2: a line before the first project=NUMBER\n"},
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) refused(test, &lines[index]);
}

static void t_the_people_of_a_project_are_read(ctest_t *test) {
    static const char rule[] = "factory: projects.conf line 6: people must be 1 to 8 GitHub logins with commas between them and no blanks\n";
    static const bad_line lines[] = {
        {"label=factory\n", "people=ann, bob\n", rule}, {"label=factory\n", "people=\n", rule}, {"label=factory\n", "people=an\"n\n", rule}};
    CHECK(test, both_with("label=factory\n", "label=factory\npeople=ann,Bob-2\n") && read_text(text));
    CHECK_EQ_STR(test, projects_find(&list, 1)->people, "ann,Bob-2");
    CHECK_EQ_STR(test, projects_find(&list, 2)->people, "");
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) refused(test, &lines[index]);
}

static void t_two_projects_never_share_number_name_or_repository(ctest_t *test) {
    static const bad_line lines[] = {
        {"project=2", "project=1", "factory: projects.conf: project 1 is there twice\n"},
        {"name=Kettle", "name=cLOCK", "factory: projects.conf: project 2 has the name of another one\n"},
        {"=someone/kettle", "=Someone/Clock", "factory: projects.conf: project 2 has the repository of another one\n"},
        {"project=1", "project=3",
         "factory: projects.conf: project 1 is not there: it may be closed, but it stays in the file\n"},
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) refused(test, &lines[index]);
    CHECK(test, !read_text(""));
    CHECK_EQ_STR(test, why_room, lines[3].why);
}

static bool long_value(const char *old, const char *key, size_t len) {
    static char line[LONG_BYTES + 32];
    size_t head = strlen(key);
    memcpy(line, key, head);
    memset(line + head, 'a', len);
    line[head + len] = 0;
    return both_with(old, line) && read_text(text);
}

typedef struct long_line {
    const char *old;
    const char *key;
    size_t most;
} long_line;

static void t_each_text_is_taken_up_to_its_limit(ctest_t *test) {
    static const long_line lines[] = {
        {"name=Clock", "name=", PROJECT_NAME_MOST},
        {"repository=someone/clock", "repository=a/", PROJECT_REPOSITORY_MOST - 2},
        {"branch=main", "branch=", PROJECT_BRANCH_MOST},
        {"label=factory-ready", "label=", PROJECT_LABEL_MOST},
        {"checks=doc/brief.md", "checks=", PROJECTS_PATH_MOST - 1},
        {"tools=/srv/tools/clock", "tools=/", PROJECTS_PATH_MOST - 1},
        {"gate_branch=main", "gate_branch=", PROJECT_BRANCH_MOST},
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, long_value(lines[index].old, lines[index].key, lines[index].most));
        CHECK(test, !long_value(lines[index].old, lines[index].key, lines[index].most + 1u));
    }
}

static bool projects_up_to(uint32_t last) {
    static const char *const names[] = {"Aa", "Bb", "Cc", "Dd"};
    static const char *const numbers[] = {"3", "4", "5", "6"};
    static const char rest[] =
        "\nbranch=main\nlabel=f\nchecks=c\nstarts=nobody\nrelease=none"
        "\nimage=i@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    size_t used;
    if (!both_with("", "")) return false;
    used = strlen(text);
    for (uint32_t number = 3; number <= last; number++) {
        const char *name = names[number - 3u];
        if (!put(&used, "\nproject=", 9) || !put(&used, numbers[number - 3u], 1) || !put(&used, "\nname=", 6)) return false;
        if (!put(&used, name, 2) || !put(&used, "\nrepository=o/", 14) || !put(&used, name, 2)) return false;
        if (!put(&used, rest, sizeof rest - 1u)) return false;
    }
    return read_text(text);
}

static void t_five_projects_fit_and_a_sixth_is_refused(ctest_t *test) {
    CHECK(test, projects_up_to(PROJECTS_MOST));
    CHECK_EQ_U64(test, list.count, PROJECTS_MOST);
    CHECK_EQ_STR(test, projects_find(&list, 5)->repository, "o/Cc");
    CHECK(test, !projects_up_to(PROJECTS_MOST + 1));
    CHECK_EQ_STR(test, why_room, "factory: projects.conf line 52: more than 5 projects\n");
}

static void t_a_file_has_a_size_and_no_zero_byte(ctest_t *test) {
    static char wide[PROJECTS_FILE_MOST + 1];
    size_t head = sizeof clock_text - 1u;
    memset(wide, '#', sizeof wide);
    memcpy(wide, clock_text, head);
    CHECK(test, read_bytes(wide, PROJECTS_FILE_MOST));
    CHECK(test, !read_bytes(wide, PROJECTS_FILE_MOST + 1));
    CHECK_EQ_STR(test, why_room, "factory: projects.conf must have at most 8,192 bytes\n");
    wide[strcspn(wide, "C") + 1u] = 0;
    CHECK(test, !read_bytes(wide, head));
    CHECK(test, strstr(why_room, "line 3: name must be") != NULL);
}

static void t_a_number_goes_up_to_999(ctest_t *test) {
    CHECK(test, both_with("project=2", "project=999") && read_text(text));
    CHECK_EQ_STR(test, projects_find(&list, 999)->name, "Kettle");
}

CTEST_SUITE("projects_read",
            {"a_file_has_a_size_and_no_zero_byte", t_a_file_has_a_size_and_no_zero_byte},
            {"a_number_goes_up_to_999", t_a_number_goes_up_to_999},
            {"two_projects_are_read_whole", t_two_projects_are_read_whole},
            {"the_words_become_the_numbers_of_the_record", t_the_words_become_the_numbers_of_the_record},
            {"a_missing_line_is_named_with_its_project", t_a_missing_line_is_named_with_its_project},
            {"a_wrong_value_is_named_with_its_line_and_never_repeated",
             t_a_wrong_value_is_named_with_its_line_and_never_repeated},
            {"a_wrong_word_or_a_line_out_of_place_is_refused", t_a_wrong_word_or_a_line_out_of_place_is_refused},
            {"the_people_of_a_project_are_read", t_the_people_of_a_project_are_read},
            {"two_projects_never_share_number_name_or_repository", t_two_projects_never_share_number_name_or_repository},
            {"each_text_is_taken_up_to_its_limit", t_each_text_is_taken_up_to_its_limit},
            {"five_projects_fit_and_a_sixth_is_refused", t_five_projects_fit_and_a_sixth_is_refused})
