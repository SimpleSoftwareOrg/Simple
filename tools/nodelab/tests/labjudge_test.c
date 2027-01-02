#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/nodelab/labdigest.h"
#include "tools/nodelab/labjudge.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);

typedef struct plant {
    const char *witness[2];
    const char *list[2];
    const char *said;
} plant;

static const char *const digests[] = {
    "0000000000000000000000000000000000000000000000000000000000000000",
    "238401d6cca4426a795abec0fa4661220034087eaf22c4dad2544f8a94c338e3",
    "cbe2c82361c4ad80ed8ed014cb10b282bebfe457c1678d12f08148e7a4cbf97f",
    "34b7dfdf7c664470f3ac175594c7bb5589d55490b4fbf94cb7404b1a879ae0d9",
    "4778f5583ea99872bc94a2ff38911231aca9225fcf0e0d70fa51ae0ac6669774",
    "18bd1f5d4464ef4636e9035830a3a6f0b003485589dbba7dffd71766842795c9",
};

static labjudge judge;
static char said[4096];

static const char good_witness[] =
    "start 1-1-6 1 node=1 pid=31 at=1000\n"
    "start 1-1-7 2 node=2 pid=31 at=1000\n"
    "start 1-1-8 3 node=2 pid=32 at=1100\n"
    "mortal 4\n"
    "start 1-1-9 4 node=3 pid=31 at=1100\n"
    "end 1-1-6 1 code=7 at=1500\n"
    "end 1-1-8 3 code=0 at=1600\n"
    "start 1-1-12 3 node=1 pid=32 at=1700\n"
    "end 1-1-12 3 code=0 at=1900\n"
    "killed node=2 from=2000 to=2300\n"
    "start 1-1-18 2 node=1 pid=33 at=9000\n"
    "end 1-1-18 2 code=3 at=9100\n";

static const char good_list[] =
    "1 job_wanted pure #0\n"
    "2 job_wanted exclusive #0\n"
    "3 job_wanted pure #0\n"
    "4 job_wanted pure #0\n"
    "5 job_wanted pure #0\n"
    "6 placed 1 node=1\n"
    "7 placed 2 node=2\n"
    "8 placed 3 node=2\n"
    "9 placed 4 node=3\n"
    "10 ended 1-1-6 1 exit 7 counts #1\n"
    "11 node 2 suspect\n"
    "12 placed 3 node=1\n"
    "13 ended 1-1-12 3 exit 0 counts #4\n"
    "14 ended 1-1-9 4 exit 137 counts #0\n"
    "15 node 2 healthy\n"
    "16 ended 1-1-7 2 lost 0 extra #0\n"
    "17 ended 1-1-8 3 exit 0 extra #3\n"
    "18 placed 2 node=1\n"
    "19 ended 1-1-18 2 exit 3 counts #5\n"
    "20 placed 5 node=2\n"
    "21 ended 1-1-20 5 lost 0 extra #0\n"
    "22 placed 5 node=3\n23 not_started 1-1-22 5\n"
    "24 placed 5 node=3\n25 not_started 1-1-24 5\n"
    "26 placed 5 node=3\n27 not_started 1-1-26 5\n"
    "28 placed 5 node=3\n29 not_started 1-1-28 5\n"
    "30 placed 5 node=3\n31 not_started 1-1-30 5\n"
    "32 placed 5 node=3\n33 not_started 1-1-32 5\n"
    "34 placed 5 node=3\n35 not_started 1-1-34 5\n"
    "36 job_dropped 5\n";

static void change(ctest_t *test, char *text, const char *good, const char *const pair[2]) {
    const char *place = pair[0] == NULL ? NULL : strstr(good, pair[0]);
    strcpy(text, good);
    CHECK(test, pair[0] == NULL || place != NULL);
    if (place == NULL) return;
    text[place - good] = '\0';
    strcat(text, pair[1]);
    strcat(text, place + strlen(pair[0]));
}

static const char *with_digests(const char *text) {
    static char full[262144];
    size_t len = 0;
    for (; *text != '\0'; text++) {
        if (*text != '#') {
            full[len++] = *text;
            continue;
        }
        text++;
        memcpy(full + len, digests[*text - '0'], LAB_DIGITS);
        len += LAB_DIGITS;
    }
    full[len] = '\0';
    return full;
}

static labverdict judge_texts(ctest_t *test, const char *witness, const char *list) {
    labverdict verdict;
    size_t len;
    judge.log = fmemopen(NULL, sizeof said, "w+");
    CHECK(test, judge.log != NULL);
    verdict = labjudge_texts(&judge, core_str_from_cstr(witness), core_str_from_cstr(with_digests(list)));
    rewind(judge.log);
    len = fread(said, 1, sizeof said - 1, judge.log);
    said[len] = '\0';
    CHECK_EQ_I64(test, fclose(judge.log), 0);
    return verdict;
}

static void check_plants(ctest_t *test, const plant *plants, size_t count, labverdict verdict) {
    static char witness[8192];
    static char list[8192];
    for (size_t index = 0; index < count; index++) {
        change(test, witness, good_witness, plants[index].witness);
        change(test, list, good_list, plants[index].list);
        CHECK_EQ_I64(test, judge_texts(test, witness, list), verdict);
        CHECK_EQ_STR(test, said, plants[index].said);
    }
}

static const plant broken[] = {
    {{"mortal 4\n", "mortal 4\nstart 1-1-6 1 node=1 pid=40 at=1200\n"}, {0}, "1-1-6 1 rule 1: a second start\n"},
    {{"mortal 4\n", "mortal 4\nstart 1-1-22 5 node=3 pid=40 at=1200\n"}, {0}, "1-1-22 5 rule 1: a start of a try closed as not started\n"},
    {{"mortal 4\n", "mortal 4\nstart 1-1-40 5 node=3 pid=40 at=1200\n"}, {0}, "1-1-40 5 rule 1: a start that the head did not place there\n"},
    {{"start 1-1-7 2 node=2", "start 1-1-7 2 node=3"}, {0}, "1-1-7 2 rule 1: a start that the head did not place there\n"},
    {{"mortal 4\n", "mortal 4\nend 1-1-20 5 code=0 at=1200\n"}, {0}, "1-1-20 5 rule 1: an end without a start of its own\n"},
    {{"mortal 4\n", "mortal 4\ntwice 1-1-18 2 node=1\n"}, {0}, "1-1-18 2 rule 2: two copies at the same time\n"},
    {{0}, {"137 counts", "137 extra"}, "- 4 rule 3: no result\n"},
    {{0}, {"4 exit 137 counts", "4 lost 0 counts"}, "1-1-9 4 rule 3: an end without a result counts\n- 4 rule 3: no result\n"},
    {{0}, {"2 lost 0 extra", "2 lost 0 counts"}, "1-1-7 2 rule 3: an end without a result counts\n"},
    {{0}, {"5 lost 0 extra", "5 lost 0 counts"}, "1-1-20 5 rule 3: an end without a result counts\n"},
    {{0}, {"5 lost 0 extra", "5 reboot 0 counts"}, "1-1-20 5 rule 3: an end without a result counts\n"},
    {{0}, {"5 lost 0 extra", "5 stopped 0 counts"}, "1-1-20 5 rule 3: an end without a result counts\n"},
    {{0}, {"8 3 exit 0 extra", "8 3 exit 0 counts"}, "1-1-8 3 rule 3: a second result\n"},
    {{"mortal 4\n", "mortal 4\nend 1-1-7 2 code=0 at=1200\n"}, {"7 2 lost 0 extra #0", "7 2 exit 0 extra #2"},
     "1-1-7 2 rule 3: an extra end of an exclusive job\n"},
    {{0}, {"2 lost 0 extra", "2 wall 0 extra"}, "1-1-7 2 rule 3: an extra end of an exclusive job\n"},
    {{"mortal 4\n", "mortal 4\nmortal 2\n"}, {"2 lost 0 extra", "2 memory 137 extra"}, "1-1-7 2 rule 3: an extra end of an exclusive job\n"},
    {{0}, {"2 lost 0 extra", "2 disk 0 extra"}, "1-1-7 2 rule 3: an extra end of an exclusive job\n"},
    {{0}, {"36 job_dropped 5\n", "36 job_dropped 5\n37 ended 1-1-6 1 exit 7 extra #1\n"}, "1-1-6 1 rule 3: a second end of one try\n"},
    {{0},
     {"24 placed 5 node=3\n25 not_started 1-1-24 5\n", "25 not_started 1-1-22 5\n"},
     "1-1-22 5 rule 3: a second end of one try\n- 5 rule 3: dropped before 8 tries\n"},
    {{0},
     {"24 placed 5 node=3\n25 not_started 1-1-24 5\n", "25 ended 1-1-22 5 stopped 0 extra #0\n"},
     "1-1-22 5 rule 3: a second end of one try\n- 5 rule 3: dropped before 8 tries\n"},
    {{0},
     {"22 placed 5 node=3\n23 not_started 1-1-22 5\n", "23 not_started 1-1-20 5\n"},
     "1-1-20 5 rule 3: a second end of one try\n- 5 rule 3: dropped before 8 tries\n"},
    {{0}, {"36 job_dropped 5\n", ""}, "- 5 rule 3: no result\n"},
    {{0}, {"23 not_started 1-1-22 5\n", ""}, "- 5 rule 3: dropped before 8 tries\n"},
    {{0}, {"36 job_dropped 5\n", "36 job_dropped 5\n37 job_dropped 4\n"}, "- 4 rule 3: dropped before 8 tries\n- 4 rule 3: dropped, but it has a result\n"},
    {{"end 1-1-6 1 code=7", "end 1-1-6 1 code=8"}, {0}, "1-1-6 1 rule 4: another code than the program had\n"},
    {{0}, {"#1", "#3"}, "1-1-6 1 rule 4: another digest than that of the output\n"},
    {{"mortal 4\n", ""}, {0}, "1-1-9 4 rule 4: an exit that the program did not note\n"},
    {{0}, {"exit 137", "exit 128"}, "1-1-9 4 rule 4: an exit that the program did not note\n"},
    {{"end 1-1-6 1 code=7 at=1500\n", ""}, {0}, "1-1-6 1 rule 4: an exit that the program did not note\n"},
    {{0}, {"17 ended 1-1-8 3 exit 0 extra #3\n", ""}, "1-1-8 3 rule 5: an end that is not stored as an exit\n"},
    {{0}, {"8 3 exit 0 extra", "8 3 stopped 0 extra"}, "1-1-8 3 rule 5: an end that is not stored as an exit\n"},
    {{"from=2000 to=2300", "from=6601 to=7000"}, {"8 3 exit 0 extra", "8 3 lost 0 extra"}, "1-1-8 3 rule 5: lost, and nobody killed its machine then\n"},
    {{"from=2000 to=2300", "from=900 to=999"}, {0}, "1-1-7 2 rule 5: lost, and nobody killed its machine then\n"},
    {{"killed node=2", "killed node=3"},
     {"2 lost 0", "2 reboot 0"},
     "1-1-7 2 rule 5: lost, and nobody killed its machine then\n1-1-20 5 rule 5: lost, and nobody killed its machine then\n"},
};

static const plant fine[] = {
    {{0}, {0}, ""},
    {{"from=2000 to=2300", "from=6600 to=7000"}, {"8 3 exit 0 extra", "8 3 lost 0 extra"}, ""},
    {{"from=2000 to=2300", "from=900 to=1000"}, {"2 lost 0", "2 reboot 0"}, ""},
    {{"killed node=2 from=2000 to=2300", "mortal 2\nmortal 5"}, {0}, ""},
    {{0}, {"exit 137", "exit 129"}, ""},
    {{0}, {"4 exit 137", "4 memory 0"}, ""},
    {{0}, {"5 lost 0", "5 stopped 0"}, ""},
    {{0}, {"2 lost 0", "2 stopped 0"}, ""},
    {{"end 1-1-8 3 code=0 at=1600\n", ""}, {"8 3 exit 0 extra", "8 3 wall 0 extra"}, ""},
};

static const plant unreadable[] = {
    {{"code=3 at=9100\n", "code=3 at=9100"}, {0}, "line 12 of the witness cannot be read\n"},
    {{"code=3 at=9100\n", "code=3 at="}, {0}, "line 12 of the witness cannot be read\n"},
    {{"start 1-1-6 1", "start  1-1-6 1"}, {0}, "line 1 of the witness cannot be read\n"},
    {{"start 1-1-6 1", "start 1-6 1"}, {0}, "line 1 of the witness cannot be read\n"},
    {{"start 1-1-6 1", "start 1-1-06 1"}, {0}, "line 1 of the witness cannot be read\n"},
    {{"start 1-1-6 1", "6 placed 1"}, {0}, "line 1 of the witness cannot be read\n"},
    {{"pid=31 at=1000", "pid=31 at=1000 "}, {0}, "line 1 of the witness cannot be read\n"},
    {{"pid=31 at=1000", "pid=31 at=9223372036854775808"}, {0}, "line 1 of the witness cannot be read\n"},
    {{"mortal 4", "mortal 6"}, {0}, "line 4 of the witness cannot be read\n"},
    {{"from=2000 to=2300", "from=2301 to=2300"}, {0}, "line 10 of the witness cannot be read\n"},
    {{0}, {"36 job_dropped 5\n", "36 job_dropped 5"}, "line 36 of the list cannot be read\n"},
    {{0}, {"1 job_wanted pure #0", "1 job_wanted pure 0#0"}, "line 1 of the list cannot be read\n"},
    {{0},
     {"1 job_wanted pure #0", "1 job_wanted pure 0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF"},
     "line 1 of the list cannot be read\n"},
    {{0}, {"2 job_wanted", "1 job_wanted"}, "line 2 of the list cannot be read\n"},
    {{0}, {"6 placed 1", "6 placed 6"}, "line 6 of the list cannot be read\n"},
    {{0}, {"1-1-6 1 exit", "1-1-6 2 exit"}, "line 10 of the list cannot be read\n"},
    {{0}, {"1-1-6 1 exit", "1-1-5 1 exit"}, "line 10 of the list cannot be read\n"},
    {{0}, {"1-1-6 1 exit", "1-1-6 1 tired"}, "line 10 of the list cannot be read\n"},
    {{0}, {"not_started 1-1-22 5", "not_started 1-1-22 4"}, "line 23 of the list cannot be read\n"},
    {{0}, {"36 job_dropped 5", "36 job_dropped 6"}, "line 36 of the list cannot be read\n"},
};

static void t_a_good_run_passes(ctest_t *test) {
    check_plants(test, fine, sizeof fine / sizeof fine[0], LAB_GOOD);
}

static void t_each_planted_fault_is_named(ctest_t *test) {
    check_plants(test, broken, sizeof broken / sizeof broken[0], LAB_BROKEN);
}

static void t_an_unreadable_line_is_named(ctest_t *test) {
    check_plants(test, unreadable, sizeof unreadable / sizeof unreadable[0], LAB_UNREADABLE);
}

static void t_the_digest_of_the_example_is_right(ctest_t *test) {
    char text[LAB_OUTPUT_BYTES];
    char digits[LAB_DIGEST_BYTES];
    core_buf_t output;
    core_buf_t digest;
    CHECK(test, core_buf_init(&output, text, sizeof text) && core_buf_init(&digest, digits, sizeof digits));
    CHECK(test, labdigest_output(12, core_str_from_cstr("1-1-14"), &output));
    CHECK_EQ_STR(test, core_buf_cstr(&output), "job 12 try 1-1-14\n");
    CHECK(test, labdigest_of(core_buf_str(&output), &digest));
    CHECK_EQ_STR(test, core_buf_cstr(&digest), "68a6097ad3447995043b7fbad38088bff923aeffacf946d0d850953fd0b6f1d2");
}

static labverdict judge_many(ctest_t *test, uint32_t jobs, uint32_t tries) {
    static char list[65536];
    size_t len = 0;
    for (uint32_t index = 1; index <= jobs + tries; index++) {
        const char *words = index <= jobs ? "job_wanted pure #0" : "placed 1 node=1";
        len += (size_t)snprintf(list + len, sizeof list - len, "%u %s\n", index, words);
    }
    return judge_texts(test, "killed node=1 from=1 to=1\n", list);
}

static void t_more_than_it_holds_is_not_fine(ctest_t *test) {
    CHECK_EQ_I64(test, judge_many(test, 256, 2048), LAB_BROKEN);
    CHECK_EQ_I64(test, judge.faults, 256);
    CHECK_EQ_I64(test, judge_many(test, 257, 0), LAB_UNREADABLE);
    CHECK_EQ_STR(test, said, "line 257 of the list cannot be read\n");
    CHECK_EQ_I64(test, judge_many(test, 1, 2049), LAB_UNREADABLE);
    CHECK_EQ_STR(test, said, "line 2050 of the list cannot be read\n");
}

static int32_t judge_files(ctest_t *test, const char *witness, const char *list) {
    char *words[] = {"labjudge", "witness", "list"};
    const char *const texts[] = {witness, list};
    int32_t code;
    CHECK_EQ_I64(test, chdir(getenv("TMPDIR")), 0);
    for (size_t index = 0; index < 2; index++) {
        FILE *file = fopen(words[1 + index], "wb");
        CHECK(test, file != NULL && fputs(texts[index], file) >= 0 && fclose(file) == 0);
    }
    code = labjudge_main(3, words);
    CHECK(test, unlink("witness") == 0 && unlink("list") == 0);
    return code;
}

static void t_an_empty_or_cut_file_is_not_fine(ctest_t *test) {
    static char list[8192];
    static char cut[8192];
    char *words[] = {"labjudge", "nowhere", "nowhere"};
    strcpy(list, with_digests(good_list));
    CHECK_EQ_I64(test, judge_files(test, good_witness, list), 0);
    CHECK_EQ_I64(test, judge_files(test, "", list), 2);
    CHECK_EQ_I64(test, judge_files(test, good_witness, ""), 2);
    CHECK_EQ_I64(test, judge_files(test, "", ""), 2);
    CHECK_EQ_I64(test, judge_files(test, "killed node=1 from=1 to=1\n", "1 node 1 suspect\n"), 2);
    CHECK_EQ_I64(test, labjudge_main(3, words), 2);
    CHECK_EQ_I64(test, labjudge_main(2, words), 2);
    for (size_t len = sizeof good_witness - 2; len > 0; len -= len < 7 ? len : 7) {
        memcpy(cut, good_witness, len);
        cut[len] = '\0';
        CHECK(test, judge_files(test, cut, list) != 0);
    }
    for (size_t len = strlen(list) - 1; len > 0; len -= len < 41 ? len : 41) {
        memcpy(cut, list, len);
        cut[len] = '\0';
        CHECK(test, judge_files(test, good_witness, cut) != 0);
    }
}

CTEST_SUITE("labjudge",
            {"each_planted_fault_is_named", t_each_planted_fault_is_named},
            {"a_good_run_passes", t_a_good_run_passes},
            {"an_unreadable_line_is_named", t_an_unreadable_line_is_named},
            {"the_digest_of_the_example_is_right", t_the_digest_of_the_example_is_right},
            {"more_than_it_holds_is_not_fine", t_more_than_it_holds_is_not_fine},
            {"an_empty_or_cut_file_is_not_fine", t_an_empty_or_cut_file_is_not_fine})
