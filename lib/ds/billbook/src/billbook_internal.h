#ifndef LIB_DS_BILLBOOK_SRC_BILLBOOK_INTERNAL_H
#define LIB_DS_BILLBOOK_SRC_BILLBOOK_INTERNAL_H

#include "lib/ds/billbook/billbook.h"

billbook_answer billbook_count_press(billbook *book, const billbook_step *step);
billbook_result billbook_open(billbook *book, const billbook_step *step);
billbook_answer billbook_add_line(billbook_bill *bill, const billbook_step *step);
billbook_answer billbook_take_back(billbook_bill *bill, const billbook_step *step);
billbook_answer billbook_put_tip(billbook_bill *bill, const billbook_step *step);
billbook_answer billbook_pay(billbook *book, billbook_bill *bill, const billbook_step *step);
billbook_answer billbook_told(billbook *book, const billbook_step *step);
void billbook_end_bill(billbook *book, billbook_bill *bill, uint8_t way);

#endif
