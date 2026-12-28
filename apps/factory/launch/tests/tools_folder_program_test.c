#include "apps/factory/launch/tests/scriptbox.h"
#include "apps/factory/launch/tools_folder.h"
#include "apps/factory/launch/tools_folder_test.h"
#include "ctest/ctest.h"

static void folder_part(ctest_t *test, const char *part) {
    static const char *const folders[] = {"tests"};
    const scriptbox_file files[] = {
        {"tools-folder", factory_tools_folder_script, factory_tools_folder_script_len},
        {"tests/tools_folder_test.sh", factory_tools_folder_test_script, factory_tools_folder_test_script_len},
    };
    const scriptbox box = {.folders = folders, .folder_count = sizeof folders / sizeof folders[0], .files = files,
                           .file_count = sizeof files / sizeof files[0], .script = "tests/tools_folder_test.sh"};
    CHECK_EQ_I64(test, scriptbox_run(&box, part), SCRIPTBOX_PASSED);
}

static void a_wrong_list_makes_nothing(ctest_t *test) {
    folder_part(test, "lists");
}

static void a_wrong_archive_makes_nothing(ctest_t *test) {
    folder_part(test, "archives");
}

static void a_link_that_leads_out_makes_nothing(ctest_t *test) {
    folder_part(test, "links");
}

static void the_folder_holds_what_the_list_names(ctest_t *test) {
    folder_part(test, "folder");
}

CTEST_SUITE("tools_folder_program", {"a_wrong_list_makes_nothing", a_wrong_list_makes_nothing},
            {"a_wrong_archive_makes_nothing", a_wrong_archive_makes_nothing},
            {"a_link_that_leads_out_makes_nothing", a_link_that_leads_out_makes_nothing},
            {"the_folder_holds_what_the_list_names", the_folder_holds_what_the_list_names})
