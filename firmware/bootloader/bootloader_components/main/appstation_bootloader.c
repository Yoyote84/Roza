#include "appstation_bootloader.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "appstation_boot_policy.h"
#include "bootloader_common.h"
#include "bootloader_flash_priv.h"
#include "esp_flash_encrypt.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "nvs.h"
#include "nvs_bootloader.h"

static const char *TAG = "appstation-boot";
static const char *APPSTATE_PARTITION = "appstate";
static const char *APPSTATE_NAMESPACE = "vhs";

typedef struct {
    uint8_t mode;
    uint8_t roza_slot;
    uint8_t external_slot;
} appstation_state_t;

static bool read_appstation_state(appstation_state_t *state)
{
    nvs_bootloader_read_list_t list[3] = {0};
    list[0].namespace_name = APPSTATE_NAMESPACE;
    list[0].key_name = "mode";
    list[0].value_type = NVS_TYPE_U8;
    list[1].namespace_name = APPSTATE_NAMESPACE;
    list[1].key_name = "roza_slot";
    list[1].value_type = NVS_TYPE_U8;
    list[2].namespace_name = APPSTATE_NAMESPACE;
    list[2].key_name = "external_slot";
    list[2].value_type = NVS_TYPE_U8;

    if (nvs_bootloader_read(APPSTATE_PARTITION, 3, list) != ESP_OK) {
        return false;
    }
    if (list[0].result_code == ESP_ERR_NVS_NOT_FOUND) {
        state->mode = 0;
        return true;
    }
    if (list[0].result_code != ESP_OK ||
        list[1].result_code != ESP_OK ||
        list[2].result_code != ESP_OK) {
        return false;
    }
    state->mode = list[0].value.u8_val;
    state->roza_slot = list[1].value.u8_val;
    state->external_slot = list[2].value.u8_val;
    return true;
}

static bool read_active_otadata(const bootloader_state_t *state,
                                esp_ota_select_entry_t entries[2],
                                int *active_index,
                                uint8_t *selected_slot)
{
    if (!state || state->app_count < 2 || state->ota_info.offset == 0 ||
        bootloader_common_read_otadata(&state->ota_info, entries) != ESP_OK) {
        return false;
    }
    const int active = bootloader_common_get_active_otadata(entries);
    if (active < 0 || entries[active].ota_seq == 0) {
        return false;
    }
    const uint32_t slot = (entries[active].ota_seq - 1U) % state->app_count;
    if (slot >= state->app_count) {
        return false;
    }
    *active_index = active;
    *selected_slot = (uint8_t)slot;
    return true;
}

/*
 * Write the new selection to the inactive otadata sector. The previous valid
 * copy remains intact until the new copy has been written and read back.
 */
static bool write_ota_selection(const bootloader_state_t *state,
                                uint8_t slot,
                                esp_ota_img_states_t ota_state)
{
    esp_ota_select_entry_t entries[2];
    int active = -1;
    uint8_t current_slot = 0xFF;
    const bool have_active = read_active_otadata(state, entries, &active, &current_slot);

    if (have_active && current_slot == slot &&
        (entries[active].ota_state == ota_state ||
         (ota_state == ESP_OTA_IMG_VALID &&
          entries[active].ota_state == ESP_OTA_IMG_UNDEFINED))) {
        return true;
    }

    const int target_copy = have_active ? (1 - active) : 0;
    const uint32_t current_seq = have_active ? entries[active].ota_seq : 0;
    uint32_t next_seq = have_active
        ? appstation_next_ota_seq(current_seq, slot, (uint8_t)state->app_count)
        : ((uint32_t)slot + 1U);
    if (next_seq == 0) {
        ESP_LOGE(TAG, "Cannot allocate an OTA sequence for slot %u", slot);
        return false;
    }

    esp_ota_select_entry_t next;
    memset(&next, 0xFF, sizeof(next));
    next.ota_seq = next_seq;
    next.ota_state = ota_state;
    next.crc = bootloader_common_ota_select_crc(&next);

    const uint32_t offset = state->ota_info.offset + (uint32_t)target_copy * FLASH_SECTOR_SIZE;
    const bool encrypted = esp_flash_encryption_enabled();
    if (bootloader_flash_erase_sector(offset / FLASH_SECTOR_SIZE) != ESP_OK ||
        bootloader_flash_write(offset, &next, sizeof(next), encrypted) != ESP_OK) {
        ESP_LOGE(TAG, "Could not write otadata copy %d", target_copy);
        return false;
    }

    esp_ota_select_entry_t verify[2];
    if (bootloader_common_read_otadata(&state->ota_info, verify) != ESP_OK) {
        ESP_LOGE(TAG, "Could not read back otadata");
        return false;
    }
    const int selected = bootloader_common_get_active_otadata(verify);
    if (selected != target_copy ||
        verify[selected].ota_seq != next_seq ||
        verify[selected].ota_state != (uint32_t)ota_state) {
        ESP_LOGE(TAG, "otadata verification failed after write");
        return false;
    }
    return true;
}

static appstation_reset_class_t classify_reset(soc_reset_reason_t reason)
{
    switch (reason) {
    case RESET_REASON_CORE_SW:
    case RESET_REASON_CPU0_SW:
    case RESET_REASON_CORE_DEEP_SLEEP:
    case RESET_REASON_CORE_USB_UART:
    case RESET_REASON_CORE_USB_JTAG:
        return APPSTATION_RESET_CONTINUE;
    default:
        return APPSTATION_RESET_RECOVER;
    }
}

static appstation_ota_state_t classify_ota_state(uint32_t state)
{
    switch (state) {
    case ESP_OTA_IMG_NEW: return APPSTATION_OTA_NEW;
    case ESP_OTA_IMG_PENDING_VERIFY: return APPSTATION_OTA_PENDING_VERIFY;
    case ESP_OTA_IMG_VALID: return APPSTATION_OTA_VALID;
    case ESP_OTA_IMG_INVALID: return APPSTATION_OTA_INVALID;
    case ESP_OTA_IMG_ABORTED: return APPSTATION_OTA_ABORTED;
    default: return APPSTATION_OTA_UNDEFINED;
    }
}

int appstation_bootloader_select(const bootloader_state_t *state,
                                 soc_reset_reason_t reset_reason)
{
    appstation_state_t saved = {0};
    if (!read_appstation_state(&saved) || saved.mode != 1) {
        return APPSTATION_NO_OVERRIDE;
    }

    esp_ota_select_entry_t entries[2];
    int active = -1;
    uint8_t selected_slot = 0xFF;
    if (!read_active_otadata(state, entries, &active, &selected_slot)) {
        ESP_LOGW(TAG, "AppState active but otadata is unavailable; force ROZA slot");
        if (saved.roza_slot < state->app_count) {
            return saved.roza_slot;
        }
        return APPSTATION_NO_OVERRIDE;
    }

    appstation_boot_input_t input = {
        .enabled = 1,
        .selected_slot = selected_slot,
        .roza_slot = saved.roza_slot,
        .external_slot = saved.external_slot,
        .slot_count = (uint8_t)state->app_count,
        .reset_class = classify_reset(reset_reason),
        .ota_state = classify_ota_state(entries[active].ota_state),
    };
    const appstation_boot_decision_t decision = appstation_boot_decide(&input);

    if (decision.action == APPSTATION_BOOT_NORMAL_OTA) {
        return APPSTATION_NO_OVERRIDE;
    }

    if (decision.action == APPSTATION_BOOT_EXTERNAL) {
        if (decision.promote_external_to_valid &&
            !write_ota_selection(state, saved.external_slot, ESP_OTA_IMG_VALID)) {
            ESP_LOGE(TAG, "Cannot preserve external firmware across reset; force ROZA");
            write_ota_selection(state, saved.roza_slot, ESP_OTA_IMG_VALID);
            return saved.roza_slot;
        }
        ESP_LOGI(TAG, "Continue external firmware in OTA slot %u", saved.external_slot);
        return APPSTATION_NO_OVERRIDE;
    }

    ESP_LOGI(TAG, "Recovery reset: return to ROZA OTA slot %u", saved.roza_slot);
    if (!write_ota_selection(state, saved.roza_slot, ESP_OTA_IMG_VALID)) {
        ESP_LOGE(TAG, "Could not persist ROZA selection; direct boot will be attempted");
    }
    return saved.roza_slot;
}
