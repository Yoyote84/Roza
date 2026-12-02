// A strong override of ESP-IDF's weak application descriptor.
 // VHS AppStation's experimental bootloader identifies the permanent manager
 // by this exact project_name. Keep this value stable across ROZA releases.
#include "sdkconfig.h"
#include "esp_app_desc.h"

#ifndef CONFIG_MMU_PAGE_SIZE
#error "ROZA app descriptor requires CONFIG_MMU_PAGE_SIZE"
#endif

const esp_app_desc_t esp_app_desc
    __attribute__((section(".rodata_desc"), used)) = {
        .magic_word = ESP_APP_DESC_MAGIC_WORD,
#ifdef CONFIG_BOOTLOADER_APP_SECURE_VERSION
        .secure_version = CONFIG_BOOTLOADER_APP_SECURE_VERSION,
#else
        .secure_version = 0,
#endif
        .version = "ROZA-ADV",
        .project_name = "ROZA-ADV",
        .time = __TIME__,
        .date = __DATE__,
#ifdef IDF_VER
        .idf_ver = IDF_VER,
#else
        .idf_ver = "v5.5.6",
#endif
#ifdef CONFIG_ESP_EFUSE_BLOCK_REV_MIN_FULL
        .min_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MIN_FULL,
#endif
#ifdef CONFIG_ESP_EFUSE_BLOCK_REV_MAX_FULL
        .max_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MAX_FULL,
#endif
        .mmu_page_size = 31 - __builtin_clz(CONFIG_MMU_PAGE_SIZE),
    };
