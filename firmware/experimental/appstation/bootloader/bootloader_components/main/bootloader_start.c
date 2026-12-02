/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 *
 * РO3А VHS AppStation experimental boot selector.
 * Based on ESP-IDF v5.5.6 bootloader_start.c and bootloader_multiboot.
 * The AppStation boot-selection and otadata persistence logic are project changes.
 * Keep this isolated: it is not the active ROZA bootloader.
 */
#include <stdbool.h>
#include <inttypes.h>
#include <sys/reent.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_rom_caps.h"
#include "soc/reset_reasons.h"
#include "bootloader_init.h"
#include "bootloader_utility.h"
#include "bootloader_common.h"
#include "bootloader_hooks.h"
#include "esp_app_desc.h"
#include "esp_image_format.h"
#include "bootloader_flash_priv.h"
#include "esp_efuse.h"
#include "appstation_boot_policy.h"

#define ROZA_MANAGER_PROJECT_NAME "ROZA-ADV"

static const char *TAG = "appstation-boot";

extern esp_err_t bootloader_common_get_partition_description(
    const esp_partition_pos_t *partition,
    esp_app_desc_t *app_desc);

static bool appstation_is_roza_manager(const esp_partition_pos_t *partition)
{
    esp_image_metadata_t image_data = {0};
    esp_app_desc_t app_desc = {0};

    if (partition == NULL || partition->offset == 0 || partition->size == 0) {
        return false;
    }

    // Reject malformed images before inspecting the application descriptor.
    if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, partition, &image_data) != ESP_OK) {
        return false;
    }
    if (bootloader_common_get_partition_description(partition, &app_desc) != ESP_OK) {
        return false;
    }

    return strncmp(app_desc.project_name,
                   ROZA_MANAGER_PROJECT_NAME,
                   sizeof(app_desc.project_name)) == 0;
}

static appstation_reset_kind_t appstation_reset_kind(void)
{
    const soc_reset_reason_t reason = esp_rom_get_reset_reason(0);

    if (reason == RESET_REASON_CHIP_POWER_ON) {
        return APPSTATION_RESET_POWER_ON;
    }
    if (reason == RESET_REASON_CORE_DEEP_SLEEP) {
        return APPSTATION_RESET_DEEP_SLEEP;
    }
    return APPSTATION_RESET_OTHER;
}

static bool appstation_persist_manager_selection(
    const bootloader_state_t *bs,
    int manager_index)
{
    const uint32_t sector_size = 0x1000;

    // The prototype is deliberately fail-closed on layouts or security modes
    // it has not qualified. The production Cardputer table has 8 KiB otadata.
    if (bs == NULL || manager_index < 0 ||
        (uint32_t)manager_index >= bs->app_count ||
        bs->ota_info.offset == 0 || bs->ota_info.size < 2 * sector_size ||
        esp_efuse_is_flash_encryption_enabled()) {
        ESP_LOGW(TAG, "Cannot persist manager selection on this Flash layout/security mode");
        return false;
    }

    esp_ota_select_entry_t current[2];
    memset(current, 0xFF, sizeof(current));
    if (bootloader_common_read_otadata(&bs->ota_info, current) != ESP_OK) {
        ESP_LOGW(TAG, "Cannot read otadata; leaving the existing selection intact");
        return false;
    }

    const int active_entry = bootloader_common_get_active_otadata(current);
    const uint32_t current_sequence =
        active_entry >= 0 ? current[active_entry].ota_seq : 0;
    uint32_t next_sequence = 0;
    int destination_entry = -1;
    if (!appstation_calculate_ota_selection(
            active_entry, current_sequence, (uint32_t)manager_index,
            bs->app_count, &next_sequence, &destination_entry)) {
        ESP_LOGW(TAG, "Cannot calculate a safe manager OTA sequence");
        return false;
    }

    esp_ota_select_entry_t selection;
    memset(&selection, 0xFF, sizeof(selection));
    selection.ota_seq = next_sequence;
    // This is a previously validated manager image, not a new OTA candidate.
    // Keep rollback enabled globally; only this explicit app-selection record
    // is UNDEFINED so ordinary manager/third-party restarts are not auto-aborted.
    selection.ota_state = ESP_OTA_IMG_UNDEFINED;
    selection.crc = bootloader_common_ota_select_crc(&selection);

    const uint32_t destination_offset =
        bs->ota_info.offset + (uint32_t)destination_entry * sector_size;
    if (bootloader_flash_erase_sector(destination_offset / sector_size) != ESP_OK) {
        ESP_LOGE(TAG, "Could not erase inactive otadata sector");
        return false;
    }
    if (bootloader_flash_write(destination_offset, &selection, sizeof(selection), false) != ESP_OK) {
        ESP_LOGE(TAG, "Could not write manager selection to otadata");
        return false;
    }

    // Read back the inactive copy and verify its CRC and slot mapping before
    // reporting success. The previous active sector remains untouched.
    esp_ota_select_entry_t verify;
    memset(&verify, 0xFF, sizeof(verify));
    if (bootloader_flash_read(destination_offset, &verify, sizeof(verify), true) != ESP_OK ||
        !bootloader_common_ota_select_valid(&verify) ||
        verify.ota_state != ESP_OTA_IMG_UNDEFINED ||
        ((verify.ota_seq - 1) % bs->app_count) != (uint32_t)manager_index) {
        ESP_LOGE(TAG, "Manager otadata read-back verification failed");
        return false;
    }

    ESP_LOGI(TAG, "Persisted РO3А slot %d in otadata (seq=%" PRIu32 ", copy=%d)",
             manager_index, next_sequence, destination_entry);
    return true;
}

static int appstation_select_partition(const bootloader_state_t *bs)
{
    const int selected = bootloader_utility_get_selected_boot_partition(bs);
    const appstation_reset_kind_t reset_kind = appstation_reset_kind();

    // On a software/watchdog/USB reset, let the selected third-party firmware
    // restart normally. A valid deep-sleep resume is attempted above before
    // this function is reached.
    if (reset_kind != APPSTATION_RESET_POWER_ON ||
        selected == INVALID_INDEX || selected == TEST_APP_INDEX ||
        (selected == FACTORY_INDEX && bs->factory.offset != 0)) {
        return selected;
    }

    // Keep an OTA-selected ROZA image as the selected image. This is important
    // for NEW/PENDING_VERIFY: ROZA must get its first-boot check and retain
    // ESP-IDF's rollback behavior if it resets before confirmation.
    const bool selected_is_roza =
        selected >= 0 && (uint32_t)selected < bs->app_count &&
        appstation_is_roza_manager(&bs->ota[selected]);
    if (selected_is_roza) {
        ESP_LOGI(TAG, "Power-on: selected slot %d is РO3А; preserving OTA selection", selected);
        return appstation_choose_boot_index(reset_kind, selected, true, selected, 1);
    }

    int first_roza_index = -1;
    unsigned int roza_image_count = 0;
    for (uint32_t i = 0; i < bs->app_count; ++i) {
        if (appstation_is_roza_manager(&bs->ota[i])) {
            if (first_roza_index < 0) {
                first_roza_index = (int)i;
            }
            ++roza_image_count;
        }
    }

    const int choice = appstation_choose_boot_index(
        reset_kind, selected, false, first_roza_index, roza_image_count);

    if (choice != selected) {
        if (!appstation_persist_manager_selection(bs, choice)) {
            ESP_LOGW(TAG, "РO3А selected for this boot, but manager selection was not persisted");
        }
        ESP_LOGI(TAG, "Power-on: returning to РO3А slot %d (selected third-party slot %d)",
                 choice, selected);
    } else if (roza_image_count == 0) {
        ESP_LOGW(TAG, "No valid РO3А manager image found; retaining ESP-IDF selection %d",
                 selected);
    } else {
        ESP_LOGW(TAG, "Found %u РO3А manager images; refusing ambiguous auto-selection",
                 roza_image_count);
    }
    return choice;
}

void __attribute__((noreturn)) call_start_cpu0(void)
{
    if (bootloader_before_init) {
        bootloader_before_init();
    }

    if (bootloader_init() != ESP_OK) {
        bootloader_reset();
    }

    if (bootloader_after_init) {
        bootloader_after_init();
    }

#ifdef CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP
    // Preserve Espressif's RTC-retained deep-sleep fast boot path.
    bootloader_utility_load_boot_image_from_deep_sleep();
#endif

    bootloader_state_t bs = {0};
    if (!bootloader_utility_load_partition_table(&bs)) {
        ESP_LOGE(TAG, "load partition table failed");
        bootloader_reset();
    }

    const int boot_index = appstation_select_partition(&bs);
    if (boot_index == INVALID_INDEX) {
        ESP_LOGE(TAG, "no valid ESP-IDF boot selection");
        bootloader_reset();
    }

#if CONFIG_SECURE_ENABLE_TEE
    bootloader_utility_load_tee_image(&bs);
#endif

    bootloader_utility_load_boot_image(&bs, boot_index);
}

#if CONFIG_LIBC_NEWLIB
struct _reent *__getreent(void)
{
    return _GLOBAL_REENT;
}
#endif
