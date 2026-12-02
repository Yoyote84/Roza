#pragma once

#include "bootloader_utility.h"
#include "soc/reset_reasons.h"

#define APPSTATION_NO_OVERRIDE (-2)

int appstation_bootloader_select(const bootloader_state_t *state,
                                 soc_reset_reason_t reset_reason);
