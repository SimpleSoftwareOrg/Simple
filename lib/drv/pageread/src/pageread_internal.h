#ifndef LIB_DRV_PAGEREAD_SRC_PAGEREAD_INTERNAL_H
#define LIB_DRV_PAGEREAD_SRC_PAGEREAD_INTERNAL_H

#include "lib/drv/pageread/pageread.h"

typedef struct pageread_verdict {
    uint8_t outcome;
    uint16_t point_x;
    uint16_t point_y;
    uint32_t first_diff;
    pagetree_box box;
} pageread_verdict;

__attribute__((warn_unused_result)) bool pageread_role_of(uint8_t byte, pagetree_role *role);
__attribute__((warn_unused_result)) bool pageread_on_start_page(const pageread_request *request);
__attribute__((warn_unused_result)) bool pageread_parse(const pageread_question *question, pageread_request *request);
__attribute__((warn_unused_result)) size_t pageread_compose(const pageread_request *request, uint32_t number, char *line);
__attribute__((warn_unused_result)) pageread_verdict pageread_judge(pageread *driver, const pageread_request *request);
void pageread_answer(pageread *driver, uint64_t request_num, pageread_verdict verdict);
void pageread_refuse(pageread *driver, uint64_t request_num, uint8_t outcome);
void pageread_flush(pageread *driver);
__attribute__((warn_unused_result)) uint64_t pageread_number_of(const pageread_question *question);
void pageread_finish(pageread *driver, pageread_verdict verdict);
void pageread_give_up(pageread *driver, uint8_t outcome);
void pageread_drop_all(pageread *driver);
void pageread_turn_line(pageread *driver);

#endif
