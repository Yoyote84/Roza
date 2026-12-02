#pragma once

#include <stdbool.h>
#include <stdint.h>

// Pure boot-selection policy shared by the host tests and the experimental
// ESP-IDF 5.5.6 bootloader. Keep hardware reads and image verification outside.
enum {
    APPSTATION_FACTORY_INDEX = -1,
    APPSTATION_TEST_APP_INDEX = -2,
    APPSTATION_INVALID_INDEX = -99,
};

typedef enum {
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

static inline bool appstation_calculate_ota_selection(
    int active_entry_index,
    uint32_t current_ota_sequence,
    uint32_t target_slot_index,
    uint32_t app_count,
    uint32_t *next_ota_sequence,
    int *destination_entry_index)
{
    if (next_ota_sequence == NULL || destination_entry_index == NULL ||
        app_count == 0 || target_slot_index >= app_count ||
        active_entry_index < -1 || active_entry_index > 1) {
        return false;
    }

    if (active_entry_index == -1) {
        *next_ota_sequence = target_slot_index + 1;
        *destination_entry_index = 0;
        return true;
    }

    // Keep the sequence increasing and prevent wraparound. Refuse the update
    // rather than create an ambiguous OTA record near UINT32_MAX.
    if (current_ota_sequence > UINT32_MAX - app_count - 1) {
        return false;
    }

    const uint32_t slot_delta =
        (target_slot_index + app_count - (current_ota_sequence % app_count)) % app_count;
    *next_ota_sequence = current_ota_sequence + 1 + slot_delta;
    *destination_entry_index = 1 - active_entry_index;
    return true;
}
