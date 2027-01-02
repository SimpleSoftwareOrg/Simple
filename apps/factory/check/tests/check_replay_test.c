#include <stdio.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/check/check.h"
#include "apps/factory/check/tests/check_plant.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);

enum { FOLDER_MODE = 0700, LEAST = 3, OLD_COUNT = 8, SAID = 65536, SHORT_TEXT = 8, LONG_TEXT = 24, CUT = 8 };

static check_work work;
static check_plant plant;
static check_report report;
static char said[SAID];

static bool recorded(const evhost_config *host, const evhost_input *inputs, uint32_t count) {
    const check_plant_file file = {.host = host, .inputs = inputs, .input_count = count};
    return check_plant_begin(&plant) && check_plant_record(&plant, &file);
}

static bool read_said(const evhost_config *host) {
    FILE *file = fmemopen(NULL, sizeof said, "w+");
    size_t used;
    if (file == NULL) return false;
    check_say(file, &report, host->application);
    rewind(file);
    used = fread(said, 1, sizeof said - 1u, file);
    said[used] = '\0';
    return fclose(file) == 0;
}

static bool says(const char *text) {
    return strstr(said, text) != NULL;
}

static check_verdict replayed(const evhost_config *host, uint64_t least_steps) {
    static posix_fs_t files;
    static posix_fs_t blobs;
    check_input input = {.host = host, .least_steps = least_steps};
    check_verdict verdict = CHECK_USAGE;
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant.folder, FOLDER_MODE}) == PORTS_KFS_OK &&
        posix_fs_open(&blobs, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant.blobs, FOLDER_MODE}) == PORTS_KFS_OK) {
        input.files = posix_fs_port(&files);
        input.blobs = posix_fs_port(&blobs);
        verdict = check_replay(&work, &input, &report);
        if (!read_said(host)) verdict = CHECK_USAGE;
    }
    posix_fs_close(&blobs);
    posix_fs_close(&files);
    return verdict;
}

static bool is_silent(const char *kind) {
    for (uint32_t index = 0; index < report.silent_count && index < CHECK_SILENT; index++) {
        if (strcmp(report.silent[index].kind, kind) == 0) return true;
    }
    return false;
}

static void t_the_present_version_gives_the_same(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(&factory_host, LEAST), CHECK_SAME);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_SAME);
    CHECK(test, report.replay.steps >= LEAST);
    CHECK(test, !report.place.found);
}

static void t_handlers_that_never_ran_are_named(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 0));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_SAME);
    CHECK(test, is_silent("ui.action"));
    CHECK(test, report.silent_count > 0 && report.silent_count < report.handlers);
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_SAME);
    CHECK(test, !is_silent("ui.action"));
}

static void t_a_short_file_proves_nothing(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_SAME);
    CHECK_EQ_I64(test, replayed(&factory_host, report.replay.steps + 1), CHECK_NOT_PROVEN);
}

static void t_another_field_is_named(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(check_plant_other_field(), 0), CHECK_DIFFERENT);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_DIFFERENT);
    CHECK(test, report.place.found && !report.place.unknown_kind);
    CHECK_EQ_U64(test, report.place.kind, SCREEN_PRESSED);
    CHECK_EQ_STR(test, report.place.kind_name, "screen.pressed");
    CHECK_EQ_STR(test, report.place.field_name, "conn");
    CHECK_EQ_U64(test, report.place.offset, report.replay.offset);
    CHECK(test, says("replay: different\n") && says("screen.pressed (kind ") && says("): conn\n"));
}

static void t_an_unknown_kind_is_named(ctest_t *test) {
    CHECK(test, recorded(check_plant_new_kind(), &check_plant_new, 1));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_DIFFERENT);
    CHECK(test, report.place.found && report.place.unknown_kind);
    CHECK_EQ_U64(test, report.place.kind, SCREEN_UI_VIEWER + 1);
    CHECK(test, report.place.offset > report.replay.offset);
    CHECK(test, says("it has more of them, or other ones") && says("a kind that this version does not know (kind "));
    CHECK_EQ_I64(test, replayed(check_plant_new_kind(), 0), CHECK_SAME);
}

static void t_a_longer_catalog_reads_the_old_file(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(check_plant_new_kind(), 0), CHECK_SAME);
    CHECK(test, is_silent("screen.planted") == false);
}

static void t_no_file_is_no_answer(ctest_t *test) {
    CHECK(test, check_plant_begin(&plant));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_NOT_PROVEN);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_MISSING);
}

static void t_another_length_is_called_so(ctest_t *test) {
    CHECK(test, recorded(check_plant_text(SHORT_TEXT), &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(check_plant_text(SHORT_TEXT), 0), CHECK_SAME);
    CHECK_EQ_I64(test, replayed(check_plant_text(LONG_TEXT), 0), CHECK_DIFFERENT);
    CHECK_EQ_STR(test, report.place.kind_name, "screen.text");
    CHECK(test, says("a record of another length here, one more, or none"));
}

static void t_a_missing_blob_proves_nothing(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(check_plant_asks_blob(), 0), CHECK_NOT_PROVEN);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.missing_blobs, 1);
}

static void t_a_torn_end_proves_nothing(ctest_t *test) {
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK(test, check_plant_cut(&plant, CUT));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_NOT_PROVEN);
    CHECK_EQ_I64(test, report.replay.result, EVREPLAY_SAME);
    CHECK(test, report.replay.torn_bytes > 0);
}

static void t_no_folder_is_made(ctest_t *test) {
    char name[] = "factory-check";
    char command[] = "replay";
    char least[] = "0";
    char *words[] = {name, command, plant.blobs, least};
    char *whole[] = {name, command, plant.folder, least};
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 4, whole), CHECK_NOT_PROVEN);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 4, words), CHECK_NOT_PROVEN);
    CHECK(test, !check_plant_has_blobs(&plant));
}

static void t_a_blob_is_read_whole_or_not_at_all(ctest_t *test) {
    static posix_fs_t files;
    static const char name[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    uint8_t hash[SHA256_BYTES];
    uint32_t bytes = OLD_COUNT;
    CHECK(test, check_plant_begin(&plant) && check_plant_blob(&plant, name, "abc") && sha256_of("abc", 3, hash));
    CHECK(test, posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){plant.blobs, FOLDER_MODE}) == PORTS_KFS_OK);
    work.blobs = (check_blobs){.files = posix_fs_port(&files)};
    CHECK_EQ_MEM(test, check_blob(&work.blobs, hash, &bytes), 3, "abc", 3);
    CHECK_EQ_U64(test, bytes, 3);
    CHECK(test, check_plant_blob(&plant, name, "abd"));
    CHECK(test, check_blob(&work.blobs, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, work.blobs.missing, 1);
    posix_fs_close(&files);
}

static void t_the_words_of_the_command(ctest_t *test) {
    char name[] = "factory-check";
    char command[] = "replay";
    char least[] = "0";
    char wrong[] = "x";
    char *words[] = {name, command, plant.folder, least};
    char *wrong_number[] = {name, command, plant.folder, wrong};
    char *wrong_command[] = {name, wrong, plant.folder};
    CHECK(test, recorded(&factory_host, &check_plant_press, 1));
    CHECK_EQ_I64(test, replayed(&factory_host, 0), CHECK_SAME);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 4, words), CHECK_SAME);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 3, words), CHECK_NOT_PROVEN);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 2, words), CHECK_USAGE);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 4, wrong_number), CHECK_USAGE);
    CHECK_EQ_I64(test, check_main(&work, &factory_host, 3, wrong_command), CHECK_USAGE);
}

CTEST_SUITE("factory_check_replay", {"the_present_version_gives_the_same", t_the_present_version_gives_the_same},
            {"handlers_that_never_ran_are_named", t_handlers_that_never_ran_are_named},
            {"a_short_file_proves_nothing", t_a_short_file_proves_nothing}, {"another_field_is_named", t_another_field_is_named},
            {"an_unknown_kind_is_named", t_an_unknown_kind_is_named},
            {"a_longer_catalog_reads_the_old_file", t_a_longer_catalog_reads_the_old_file},
            {"no_file_is_no_answer", t_no_file_is_no_answer},
            {"a_blob_is_read_whole_or_not_at_all", t_a_blob_is_read_whole_or_not_at_all},
            {"another_length_is_called_so", t_another_length_is_called_so},
            {"a_missing_blob_proves_nothing", t_a_missing_blob_proves_nothing},
            {"a_torn_end_proves_nothing", t_a_torn_end_proves_nothing}, {"no_folder_is_made", t_no_folder_is_made},
            {"the_words_of_the_command", t_the_words_of_the_command})
