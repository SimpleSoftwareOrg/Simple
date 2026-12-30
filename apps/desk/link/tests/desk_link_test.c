#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/desk/link/desk_link.h"
#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "ctest/ctest.h"
#include "lib/io/posix_fs/own_file.h"
#include "tools/desk/desk_lib_text.h"

extern char *mkdtemp(char *template_name);
extern int32_t symlink(const char *target_path, const char *link_path);

enum { LINK_PATH_MOST = 256, LINK_TEXT_MOST = 1024 };

static const char link_address[] = "https://form.test.example/event/show/one";
static const char link_old[] = "the page before\n";

static desk_pages_plan link_loaded;
static desk_link_room link_room;
static desk_link_pair link_pair;
static char link_folder[LINK_PATH_MOST];
static posix_fs_sys_t link_files;
static posix_fs_t link_store;

static core_str_t link_path(core_buf_t *room, char text[LINK_PATH_MOST], const char *name) {
    (void)core_buf_init(room, text, LINK_PATH_MOST);
    core_buf_put_str(room, core_str_from_cstr(link_folder));
    core_buf_put_str(room, core_str_from_cstr("/"));
    core_buf_put_str(room, core_str_from_cstr(name));
    return core_buf_str(room);
}

static bool link_put(const char *name, const char *text) {
    static char path[LINK_PATH_MOST];
    core_buf_t room;
    (void)link_path(&room, path, name);
    int file = open(path, O_WRONLY | O_CREAT | O_TRUNC, (mode_t)0644);
    bool good = file >= 0 && write(file, text, strlen(text)) == (ssize_t)strlen(text);
    return close(file) == 0 && good;
}

static bool link_holds(const char *name, core_str_t want) {
    static char path[LINK_PATH_MOST];
    static char found[LINK_TEXT_MOST];
    core_buf_t room;
    (void)link_path(&room, path, name);
    int file = open(path, O_RDONLY);
    ssize_t used = read(file, found, sizeof found);
    (void)close(file);
    return used >= 0 && core_str_eq((core_str_t){found, (size_t)used}, want);
}

static bool link_open(const char *hosts) {
    const char *base = getenv("TMPDIR");
    core_buf_t room;
    (void)core_buf_init(&room, link_folder, sizeof link_folder);
    core_buf_put_str(&room, core_str_from_cstr(base != NULL && base[0] != '\0' ? base : "."));
    core_buf_put_str(&room, core_str_from_cstr("/desklink.XXXXXX"));
    if (mkdtemp(link_folder) == NULL || !desk_pages_look(&link_loaded)) {
        return false;
    }
    memcpy(link_pair.plan_hash, link_loaded.plan_hash, sizeof link_pair.plan_hash);
    memcpy(link_pair.site_hash, link_loaded.site_hash, sizeof link_pair.site_hash);
    link_files = posix_fs_own_sys();
    return posix_fs_open(&link_store, &link_files, NULL, (posix_fs_dir_t){link_folder, 0700}) == PORTS_KFS_OK && link_put("hosts", hosts) &&
           link_put("start.html", link_old);
}

static bool link_close(void) {
    static const char *const names[] = {"hosts", "start.html", ".start.html.tmp", "other"};
    static char path[LINK_PATH_MOST];
    core_buf_t room;
    posix_fs_close(&link_store);
    for (uint32_t idx = 0; idx < sizeof names / sizeof names[0]; idx++) {
        (void)link_path(&room, path, names[idx]);
        (void)unlink(path);
        (void)rmdir(path);
    }
    return rmdir(link_folder) == 0;
}

static desk_link_answer link_write(void) {
    desk_link_folders folders = {posix_fs_port(&link_store), posix_fs_port(&link_store)};
    return desk_link_write(&folders, &link_room, &link_loaded, &link_pair);
}

static bool link_old_stays(void) {
    return link_holds("start.html", core_str_from_cstr(link_old));
}

static void link_expand(core_buf_t *out, core_str_t form) {
    core_str_t before = {NULL, 0};
    core_str_t after = {NULL, 0};
    core_str_t text = {NULL, 0};
    core_str_t rest = {NULL, 0};
    if (core_str_split_once(form, core_str_from_cstr("%s"), &before, &after) &&
        core_str_split_once(after, core_str_from_cstr("\\n'"), &text, &rest)) {
        core_buf_put_str(out, before);
        core_buf_put_str(out, core_str_from_cstr(link_address));
        core_buf_put_str(out, text);
        core_buf_put_str(out, core_str_from_cstr("\n"));
    }
}

static void t_the_bytes_are_those_of_the_script(ctest_t *test) {
    static char script[LINK_TEXT_MOST];
    static char own[LINK_TEXT_MOST];
    core_buf_t from_script;
    core_buf_t from_code;
    core_str_t before = {NULL, 0};
    core_str_t body = {NULL, 0};
    core_str_t form = {NULL, 0};
    CHECK(test, desk_pages_look(&link_loaded));
    CHECK(test, core_buf_init(&from_script, script, sizeof script) && core_buf_init(&from_code, own, sizeof own));
    CHECK(test, core_str_split_once(core_str_from_cstr((const char *)desk_lib_text), core_str_from_cstr("\ndesk_write_page() {"), &before, &body));
    CHECK(test, core_str_split_once(body, core_str_from_cstr("printf '"), &before, &form));
    link_expand(&from_script, form);
    CHECK(test, desk_link_page(&from_code, &link_loaded.plan.start));
    CHECK(test, core_buf_str(&from_script).len > sizeof link_address);
    CHECK(test, core_str_eq(core_buf_str(&from_script), core_buf_str(&from_code)));
}

typedef struct link_host_case {
    const char *hosts;
    const char *host;
    bool only_test;
    bool good;
} link_host_case;

static void t_a_host_is_listed_by_whole_labels(ctest_t *test) {
    static const link_host_case cases[] = {
        {"form.test.example\n", "form.test.example", true, true},
        {"a.test.example\nform.test.example", "form.test.example", true, true},
        {"*.test.example\n", "form.test.example", true, true},
        {"*.form.test.example\n", "form.test.example", true, false},
        {"*.test.example\n", "test.example", true, false},
        {"*.house.test.example\n", "warehouse.test.example", true, false},
        {"*.house.test.example\n", "ware.house.test.example", true, true},
        {"orm.test.example\n", "form.test.example", true, false},
        {"form.test.example.other.example\n", "form.test.example", false, false},
        {"form.test.example\nhouse.example\n", "form.test.example", true, false},
        {"form.test.example\nhouse.example\n", "form.test.example", false, true},
        {"form.test.example\nxtest.example\n", "form.test.example", true, false},
        {"form.test.example\n\n", "form.test.example", true, false},
        {"form.test.example\nFORM.test.example\n", "form.test.example", true, false},
        {"form.test.example\r\n", "form.test.example", true, false},
        {"form.test.example.\n", "form.test.example", true, false},
        {"", "form.test.example", true, false},
        {"form.test.example\n", "", true, false},
    };
    for (uint32_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        bool found = desk_link_host_ok(core_str_from_cstr(cases[idx].hosts), core_str_from_cstr(cases[idx].host), cases[idx].only_test);
        CHECK_EQ_U64(test, found ? idx + 100u : idx, cases[idx].good ? idx + 100u : idx);
    }
}

static void t_the_list_has_at_most_256_lines(ctest_t *test) {
    static char text[DESK_LINK_HOSTS_MOST];
    core_buf_t hosts;
    CHECK(test, core_buf_init(&hosts, text, sizeof text));
    for (uint32_t line = 0; line < DESK_LINK_HOST_LINES_MOST; line++) {
        core_buf_put_str(&hosts, core_str_from_cstr("form.test.example\n"));
    }
    CHECK(test, desk_link_host_ok(core_buf_str(&hosts), core_str_from_cstr("form.test.example"), true));
    core_buf_put_str(&hosts, core_str_from_cstr("form.test.example\n"));
    CHECK(test, !desk_link_host_ok(core_buf_str(&hosts), core_str_from_cstr("form.test.example"), true));
}

static void t_the_link_of_the_loaded_plan_is_written(ctest_t *test) {
    static char own[LINK_TEXT_MOST];
    static char path[LINK_PATH_MOST];
    core_buf_t page;
    core_buf_t room;
    struct stat found;
    CHECK(test, link_open("form.test.example\nplayer.test.example\n"));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_WRITTEN);
    CHECK_EQ_U64(test, link_write(), DESK_LINK_WRITTEN);
    CHECK(test, core_buf_init(&page, own, sizeof own) && desk_link_page(&page, &link_loaded.plan.start));
    CHECK(test, link_holds("start.html", core_buf_str(&page)));
    (void)link_path(&room, path, "start.html");
    CHECK(test, stat(path, &found) == 0 && (found.st_mode & 0777u) == 0644u);
    CHECK(test, link_close());
}

static void t_another_plan_writes_nothing(ctest_t *test) {
    CHECK(test, link_open("form.test.example\n"));
    link_pair.plan_hash[31] ^= 1u;
    CHECK_EQ_U64(test, link_write(), DESK_LINK_OTHER_PLAN);
    link_pair.plan_hash[31] ^= 1u;
    link_pair.site_hash[0] ^= 1u;
    CHECK_EQ_U64(test, link_write(), DESK_LINK_OTHER_PLAN);
    link_pair.site_hash[0] ^= 1u;
    link_loaded.ready = false;
    CHECK_EQ_U64(test, link_write(), DESK_LINK_OTHER_PLAN);
    CHECK(test, link_old_stays());
    CHECK(test, link_close());
}

static void t_a_host_that_the_guest_may_not_reach_writes_nothing(ctest_t *test) {
    CHECK(test, link_open("player.test.example\n"));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_put("hosts", "form.test.example\nhouse.example\n"));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_old_stays());
    CHECK(test, link_close());
}

static void t_a_host_that_is_not_our_test_page_writes_nothing(ctest_t *test) {
    static const char other[] = "house.example";
    CHECK(test, link_open("form.test.example\nhouse.example\n"));
    memcpy(link_loaded.plan.start.host, other, sizeof other);
    link_loaded.plan.start.host_len = sizeof other - 1u;
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_put("hosts", "house.example\n"));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_old_stays());
    CHECK(test, link_close());
    CHECK(test, link_open("form.test.example\n"));
    memcpy(link_loaded.site.hosts[0].name, other, sizeof other);
    link_loaded.site.hosts[0].len = sizeof other - 1u;
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_old_stays());
    CHECK(test, link_close());
}

static bool link_point(const char *name) {
    static char path[LINK_PATH_MOST];
    core_buf_t room;
    (void)link_path(&room, path, name);
    (void)unlink(path);
    return symlink("other", path) == 0;
}

static void link_way_is_barred(ctest_t *test, const char *name) {
    CHECK(test, link_open("form.test.example\n"));
    CHECK(test, link_put("other", link_old));
    CHECK(test, link_point(name));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_CANNOT_WRITE);
    CHECK(test, link_holds("other", core_str_from_cstr(link_old)));
    CHECK(test, link_old_stays());
    CHECK(test, link_close());
}

static void t_a_name_in_the_way_is_not_followed(ctest_t *test) {
    link_way_is_barred(test, "start.html");
    link_way_is_barred(test, ".start.html.tmp");
}

static void t_a_list_behind_another_name_is_not_read(ctest_t *test) {
    CHECK(test, link_open("form.test.example\n"));
    CHECK(test, link_put("other", "form.test.example\n"));
    CHECK(test, link_point("hosts"));
    CHECK_EQ_U64(test, link_write(), DESK_LINK_HOST_NOT_LISTED);
    CHECK(test, link_close());
}

static void t_a_folder_in_the_way_is_refused(ctest_t *test) {
    static char path[LINK_PATH_MOST];
    core_buf_t room;
    CHECK(test, link_open("form.test.example\n"));
    (void)link_path(&room, path, "start.html");
    CHECK(test, unlink(path) == 0);
    CHECK_EQ_U64(test, link_write(), DESK_LINK_CANNOT_WRITE);
    CHECK(test, mkdir(path, (mode_t)0700) == 0);
    CHECK_EQ_U64(test, link_write(), DESK_LINK_CANNOT_WRITE);
    CHECK(test, link_close());
}

CTEST_SUITE("desk_link",
            {"the_bytes_are_those_of_the_script", t_the_bytes_are_those_of_the_script},
            {"a_host_is_listed_by_whole_labels", t_a_host_is_listed_by_whole_labels},
            {"the_list_has_at_most_256_lines", t_the_list_has_at_most_256_lines},
            {"the_link_of_the_loaded_plan_is_written", t_the_link_of_the_loaded_plan_is_written},
            {"another_plan_writes_nothing", t_another_plan_writes_nothing},
            {"a_host_that_the_guest_may_not_reach_writes_nothing", t_a_host_that_the_guest_may_not_reach_writes_nothing},
            {"a_host_that_is_not_our_test_page_writes_nothing", t_a_host_that_is_not_our_test_page_writes_nothing},
            {"a_name_in_the_way_is_not_followed", t_a_name_in_the_way_is_not_followed},
            {"a_list_behind_another_name_is_not_read", t_a_list_behind_another_name_is_not_read},
            {"a_folder_in_the_way_is_refused", t_a_folder_in_the_way_is_refused})
