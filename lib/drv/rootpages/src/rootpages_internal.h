#ifndef LIB_DRV_ROOTPAGES_SRC_ROOTPAGES_INTERNAL_H
#define LIB_DRV_ROOTPAGES_SRC_ROOTPAGES_INTERNAL_H

#include "lib/drv/rootpages/rootpages.h"

void root_pages_say_off(const root_crew *crew, const char *cause);

__attribute__((warn_unused_result)) root_page_ports root_pages_ports(root_memory *memory, const root_world *world);

__attribute__((warn_unused_result)) root_page_log root_pages_log(void *context);

#endif
