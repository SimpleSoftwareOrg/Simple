#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_REQUEST_PRIV_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_SRC_FACEBOOK_REQUEST_PRIV_H

#include "systems/posting/channels/facebook/facebook_request.h"

__attribute__((warn_unused_result)) facebook_build_reason facebook_request_validate_input(const facebook_request_input *input,
                                                    const editorial_channel_desc *desc);

#endif
