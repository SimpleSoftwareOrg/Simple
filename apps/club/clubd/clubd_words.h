#ifndef APPS_CLUB_CLUBD_CLUBD_WORDS_H
#define APPS_CLUB_CLUBD_CLUBD_WORDS_H

#include <stdint.h>

extern const char clubd_names_folder[];

__attribute__((warn_unused_result)) int32_t clubd_words_without_folder(int32_t count, char **words);
__attribute__((warn_unused_result)) int32_t clubd_words(int32_t count, char **words);

#endif
