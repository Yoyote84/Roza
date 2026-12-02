#pragma once

#include <stdbool.h>

// Pure boot-selection policy shared by the host tests and the experimental
// ESP-IDF 5.5.6 bootloader. Keep hardware reads and image verification outside.
enum {\n    APPSTATION_FACTORY_INDEX = -1,\n    APPSTATION_TEST_APP_INDEX = -2,\n    APPSTATION_INVALID_INDEX = -99,\n};\n\ntypedef enum {
    APPSTATION_RESET_POWER_ON = 0,
    APPSTATION_RESET_DEEP_SLEEP = 1,
    APPSTATION_RESET_OTHER = 2,
} appstation_reset_kind_t;

static inline int appstation_choose_boot_index(
    appstation_reset_kind_t reset_kind,
    int selected_index,
    bool selected_is_roza_manager,
    int first_roza_index,
    unsigned int roza_image_count)
{
    // Do not second-guess ESP-IDF's invalid/fallback selection.
    if (selected_index == APPSTATION_INVALID_INDEX ||
        selected_index == APPSTATION_TEST_APP_INDEX) {
        return selected_index;
    }

    // Only a true cold power-on returns to ROZA. A deep-sleep wake and all
    // software/watchdog/USB resets keep the currently selected application.
    if (reset_kind != APPSTATION_RESET_POWER_ON) {
        return selected_index;
    }

    // Critical for OTA: when ESP-IDF has selected a new ROZA image in
    // NEW/PENDING_VERIFY, leave it selected so ROZA can confirm or roll back.
    if (selected_is_roza_manager) {
        return selected_index;
    }

    // Never guess if the manager is missing or if more than one candidate
    // exists. The caller retains ESP-IDF's standard selected partition.
    if (roza_image_count == 1 && first_roza_index >= 0) {
        return first_roza_index;
    }

    return selected_index;
}
