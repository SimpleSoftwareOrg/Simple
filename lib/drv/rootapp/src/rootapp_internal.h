#ifndef LIB_DRV_ROOTAPP_SRC_ROOTAPP_INTERNAL_H
#define LIB_DRV_ROOTAPP_SRC_ROOTAPP_INTERNAL_H

#include "lib/drv/rootapp/rootapp.h"

__attribute__((warn_unused_result)) rootapp_state rootapp_say(rootapp *application, const char *text);
__attribute__((warn_unused_result)) rootapp_state rootapp_say_seat(rootapp *application);
__attribute__((warn_unused_result)) bool rootapp_contexts(rootapp *application);

#endif
