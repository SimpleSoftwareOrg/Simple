#ifndef LIB_FMT_ISSUETEXT_SRC_ISSUETEXT_INTERNAL_H
#define LIB_FMT_ISSUETEXT_SRC_ISSUETEXT_INTERNAL_H

#include "lib/fmt/issuetext/issuetext.h"

typedef struct fmtissue_line {
    const char *text;
    uint32_t at;
    uint32_t end;
} fmtissue_line;

typedef struct fmtissue_heading {
    fmtissue_section section;
    uint32_t level;
    uint32_t past;
} fmtissue_heading;

__attribute__((warn_unused_result)) bool fmtissue_is_blank(char sign);
__attribute__((warn_unused_result)) bool fmtissue_is_digit(char sign);
__attribute__((warn_unused_result)) uint32_t fmtissue_blanks(const fmtissue_line *line, uint32_t at);
__attribute__((warn_unused_result)) uint32_t fmtissue_run_of(const fmtissue_line *line, uint32_t at, char sign);
__attribute__((warn_unused_result)) fmtissue_place fmtissue_trim(const char *text, uint32_t start, uint32_t end);
__attribute__((warn_unused_result)) bool fmtissue_word_at(const fmtissue_line *line, uint32_t at, const char *word);
__attribute__((warn_unused_result)) uint32_t fmtissue_past_remark(const fmtissue_line *line, uint32_t at);

__attribute__((warn_unused_result)) fmtissue_heading fmtissue_heading_of(const fmtissue_line *line);

__attribute__((warn_unused_result)) bool fmtissue_reference(fmtissue_line *line, fmtissue_number *number);
void fmtissue_keep_number(fmtissue *parts, const fmtissue_number *number);
void fmtissue_keep_parent(fmtissue *parts, const fmtissue_number *number);
void fmtissue_take_list(fmtissue *parts, fmtissue_line line, fmtissue_tie tie);
void fmtissue_take_parents(fmtissue *parts, fmtissue_line line);

__attribute__((warn_unused_result)) uint32_t fmtissue_past_markers(const fmtissue_line *line, uint32_t at);
void fmtissue_take_line(fmtissue *parts, fmtissue_section section, fmtissue_line line);

#endif
