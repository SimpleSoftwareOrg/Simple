#ifndef APPS_CLUB_EXCHANGE_TESTS_STATES_FILE_H
#define APPS_CLUB_EXCHANGE_TESTS_STATES_FILE_H

#include <stdbool.h>

#include "lib/rt/evhost/evhost.h"

typedef enum { STATES_FILE_SWITCH = 0, STATES_FILE_RESUMED, STATES_FILE_STARTED, STATES_FILES } states_file;

__attribute__((warn_unused_result)) bool states_file_old(void);
__attribute__((warn_unused_result)) bool states_file_keep(states_file place);
__attribute__((warn_unused_result)) bool states_file_back(states_file place);
__attribute__((warn_unused_result)) bool states_file_same(states_file left, states_file right);
void states_file_later(void);
void states_file_ports(evhost_config *config);

#endif
