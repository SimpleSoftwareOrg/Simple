#ifndef SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_SRC_FROM_ACCOUNTS_INTERNAL_H
#define SYSTEMS_NOTICES_FORYOU_FROM_ACCOUNTS_SRC_FROM_ACCOUNTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/notices/foryou/from_accounts/from_accounts.h"

typedef struct from_accounts_writer {
    unsigned char *bytes;
    uint16_t room;
    uint16_t used;
    bool failed;
} from_accounts_writer;

void from_accounts_write_title(from_accounts_writer *writer, const from_accounts_fact *fact);
void from_accounts_write_words(from_accounts_writer *writer, const from_accounts_fact *fact, uint16_t kind, bool until_known);
void from_accounts_write_choices(from_accounts_writer *writer, const notice_kind_row *row);

#endif
