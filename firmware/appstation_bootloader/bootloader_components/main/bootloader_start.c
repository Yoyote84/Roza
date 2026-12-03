/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 * SPDX-License-Identifier: Apache-2.0
 *
 * РO3А VHS AppStation boot policy prototype.
 * Based on ESP-IDF v5.5.6:
 * components/bootloader/subproject/main/bootloader_start.c
 *
 * Rule under test:
 * - chip power-on: start the factory/manager application.
 * - other reset causes: preserve ESP-IDF's selected application (software
 *   restart and deep-sleep resume can therefore continue the selected app).
 *
 * This file is built as a separate prototype. It is NOT wired into ROZA's
 * production firmware build or flash package.
 */
#include <stdbool.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_rom_caps.h"
#include "bootloader_init.h"
#include "bootloader_utility.h"
#include "bootloader_common.h"
#include "bootloader_hooks.h"

static const char *TAG = "roza_appstation_boot";
static int select_partition_number(bootloader_state_t *bs);
static int selected_boot_partition(const bootloader_state_t *bs);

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
    bootloader_utility_load_boot_image_from_deep_sleep();
#endif

    bootloader_state_t bs = {0};
    int boot_index = select_partition_number(&bs);
    if (boot_index == INVALID_INDEX) {
        ESP_LOGE(TAG, "No bootable application; resetting to ROM recovery path");
        bootloader_reset();
    }

#if CONFIG_SECURE_ENABLE_TEE
    bootloader_utility_load_tee_image(&bs);
#endif

    bootloader_utility_load_boot_image(&bs, boot_index);
}

static int select_partition_number(bootloader_state_t *bs)
{
    if (!bootloader_utility_load_partition_table(bs)) {
        ESP_LOGE(TAG, "Partition table load failed");
        return INVALID_INDEX;
    }
    return selected_boot_partition(bs);
}

static int selected_boot_partition(const bootloader_state_t *bs)
{
    int boot_index = bootloader_utility_get_selected_boot_partition(bs);
    if (boot_index == INVALID_INDEX) {
        return boot_index;
    }

    /*
     * Do not change ESP-IDF's OTA selection/rollback machinery here.
     * The cold-start manager rule is applied only after the normal selector
     * has validated otadata and the candidate application.
     */
    if (esp_rom_get_reset_reason(0) == RESET_REASON_CHIP_POWER_ON) {
        if (bs->factory.offset != 0) {
            ESP_LOGI(TAG, "Power-on: launching AppStation manager (factory)");
            return FACTORY_INDEX;
        }
        ESP_LOGW(TAG, "No factory manager partition; keeping ESP-IDF selection");
    }

    return boot_index;
}

#if CONFIG_LIBC_NEWLIB
struct _reent *__getreent(void)
{
    return _GLOBAL_REENT;
}
#endif
