// A strong override of ESP-IDF's weak application descriptor.
 // VHS AppStation's experimental bootloader identifies the permanent manager
 // by this exact project_name. Keep this value stable across ROZA releases.
#include "esp_app_desc.h"

const esp_app_desc_t esp_app_desc
    __attribute__((section(".rodata_desc"), used)) = {
        .magic_word = ESP_APP_DESC_MAGIC_WORD,
        .version = "ROZA-ADV",
        .project_name = "ROZA-ADV",
        .idf_ver = "",
    };
