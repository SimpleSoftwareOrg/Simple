#include "apps/club/exchange/exchange_before.h"
#include "lib/drv/rootapp/rootapp_export.h"

const rootapp_export simple_application = {.contract = ROOTAPP_CONTRACT,
                                            .text = {ROOTAPP_TEXT_0, ROOTAPP_TEXT_1, ROOTAPP_TEXT_2, ROOTAPP_TEXT_3},
                                            .shape = ROOTAPP_SHAPE,
                                            .config = &exchange_before_config};
