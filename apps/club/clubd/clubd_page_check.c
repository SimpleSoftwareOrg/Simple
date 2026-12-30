#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/screens/clubd_screens.h"

bool clubd_blocks_check(size_t room, char *problem, uint32_t capacity) {
    core_str_t name = clubd_screens_unfit(room);
    core_buf_t line;
    if (name.len == 0) return true;
    if (!core_buf_init(&line, problem, capacity)) return false;
    core_buf_put_str(&line, core_str_from_cstr("the page's block "));
    core_buf_put_str(&line, name);
    core_buf_put_str(&line, core_str_from_cstr(" does not fit what it reads"));
    return false;
}
