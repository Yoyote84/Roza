/*
 * Experimental РO3А VHS AppStation boot selector.
 *
 * Based on Espressif ESP-IDF v5.5.6's bootloader_multiboot example and stock
 * bootloader_start.c. Keep this isolated: it is not the active ROZA bootloader.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdbool.h>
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
