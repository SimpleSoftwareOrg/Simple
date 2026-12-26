#include "tools/nodelab/labjudge.h"

enum { LAB_FILE_BYTES = 1048576, LAB_FILES = 2 };

static labjudge judge;
static char texts[LAB_FILES][LAB_FILE_BYTES];

static bool read_file(const char *path, char *text, core_str_t *found) {
    FILE *stream = fopen(path, "rb");
    bool good;
    if (stream == NULL) return false;
    *found = (core_str_t){text, fread(text, 1, LAB_FILE_BYTES, stream)};
    good = ferror(stream) == 0 && found->len < LAB_FILE_BYTES;
    (void)fclose(stream);
    return good;
}

int32_t labjudge_main(int32_t count, char **words) {
    core_str_t found[LAB_FILES];
    labverdict verdict;
    if (count != 1 + LAB_FILES) {
        (void)fprintf(stderr, "labjudge: WITNESS LIST\n");
        return LAB_UNREADABLE;
    }
    for (uint32_t index = 0; index < LAB_FILES; index++) {
        if (!read_file(words[1 + index], texts[index], &found[index])) {
            (void)fprintf(stderr, "labjudge: %s cannot be read, or is too long\n", words[1 + index]);
            return LAB_UNREADABLE;
        }
    }
    judge.log = stdout;
    verdict = labjudge_texts(&judge, found[0], found[1]);
    if (verdict == LAB_GOOD) (void)fprintf(stdout, "fine: %u jobs, %u tries\n", judge.job_count, judge.try_count);
    return fflush(stdout) == 0 ? (int32_t)verdict : LAB_UNREADABLE;
}
