#ifndef APPS_FACTORY_LOOP_ISSUE_LOOPISSUE_H
#define APPS_FACTORY_LOOP_ISSUE_LOOPISSUE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/issue/loopconf.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LOOPISSUE_NEEDS = 64, LOOPISSUE_LABELS = 100, LOOPISSUE_PULLS = 100, LOOPISSUE_FILES = 10000, LOOPISSUE_COMMENTS = 1000 };

typedef struct loopissue_need {
    core_str_t repo;
    uint64_t number;
} loopissue_need;

typedef struct loopissue_needs {
    loopissue_need need[LOOPISSUE_NEEDS];
    uint32_t count;
    bool cut;
} loopissue_needs;

typedef struct loopissue {
    int64_t number;
    core_str_t state;
    core_str_t author;
    core_str_t title;
    core_str_t body;
    core_str_t label[LOOPISSUE_LABELS];
    uint32_t labels;
    core_str_t own[LOOPISSUE_COMMENTS];
    uint32_t owns;
} loopissue;

typedef struct loopissue_pull {
    int64_t number;
    core_str_t body;
    const core_str_t *file;
    uint32_t files;
    bool draft;
} loopissue_pull;

typedef struct loopissue_pulls {
    loopissue_pull pull[LOOPISSUE_PULLS];
    core_str_t file[LOOPISSUE_FILES];
    uint32_t count;
    uint32_t files;
} loopissue_pulls;

typedef struct loopissue_neighbour {
    int64_t issue;
    bool has_patch;
    core_str_t text;
} loopissue_neighbour;

typedef struct loopissue_neighbours {
    const loopissue_neighbour *one;
    uint32_t count;
} loopissue_neighbours;

typedef enum loopissue_fit { LOOPISSUE_FITS = 0, LOOPISSUE_LATER, LOOPISSUE_NEVER } loopissue_fit;

__attribute__((warn_unused_result)) bool loopissue_has_done_list(core_str_t body);
void loopissue_put_quoted(core_str_t text, size_t most, core_buf_t *into);
void loopissue_put_done(core_str_t body, size_t most, core_buf_t *into);
__attribute__((warn_unused_result)) bool loopissue_names_judge(core_str_t text, const loopconf_words *judges);
__attribute__((warn_unused_result)) bool loopissue_is_decision(core_str_t comment);
void loopissue_put_text(const loopissue *issue, const loopconf *conf, core_buf_t *into);
void loopissue_read_needs(core_str_t body, core_str_t repo, loopissue_needs *needs);
__attribute__((warn_unused_result)) loopissue_fit loopissue_judge(const loopissue *issue, const loopconf *conf, bool ours, core_buf_t *why);
__attribute__((warn_unused_result)) const loopissue_pull *loopissue_waits_for_pull(const loopissue *issue, const loopissue_pulls *pulls, core_buf_t *why);
__attribute__((warn_unused_result)) const loopissue_neighbour *loopissue_waits_for_neighbour(const loopissue *issue, const loopissue_neighbours *neighbours,
                                                                                             core_buf_t *why);

#endif
