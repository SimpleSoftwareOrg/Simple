#ifndef LIB_DS_FAULTBOOK_SRC_FAULTBOOK_INTERNAL_H
#define LIB_DS_FAULTBOOK_SRC_FAULTBOOK_INTERNAL_H

#include <stdint.h>

#include "lib/ds/faultbook/faultbook.h"

faultbook_fault *faultbook_row(faultbook *book, uint64_t fault);
void faultbook_end(faultbook *book, faultbook_fault *row, faultbook_how how, uint32_t day);
faultbook_rc faultbook_enter(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_name_kind(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_finish_sweep(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_choose(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_prove(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_excuse(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_close(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_open_again(faultbook *book, const faultbook_fact *fact);

#endif
