#ifndef HOUSE_ACCESS_PART_H
#define HOUSE_ACCESS_PART_H

#include <stddef.h>

#include "systems/house/shared/house_access/house_access.h"

__attribute__((warn_unused_result)) bool house_access_admitted(const house_caller *caller);
__attribute__((warn_unused_result)) bool house_access_is_owner(const house_caller *caller);
__attribute__((warn_unused_result)) house_verdict house_access_verdict(uint8_t answer, uint8_t audit);
__attribute__((warn_unused_result)) house_verdict house_access_allowed(void);
__attribute__((warn_unused_result)) house_verdict house_access_refused(void);

#endif
