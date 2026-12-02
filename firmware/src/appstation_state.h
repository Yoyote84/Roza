#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <esp_partition.h>

bool appstationInit();
bool appstationPrepareLaunch(const esp_partition_t *target);
bool appstationClearLaunchIfRunningRoza();
