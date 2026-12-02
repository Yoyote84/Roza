#include "appstation_state.h"

#include <esp_err.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <string.h>

namespace {
constexpr char kPartition[] = "appstate";
constexpr char kNamespace[] = "vhs";
constexpr char kModeKey[] = "mode";
constexpr char kRozaSlotKey[] = "roza_slot";
constexpr char kExternalSlotKey[] = "external_slot";
constexpr uint8_t kExternalMode = 1;

bool initialized = false;

struct LaunchState {
    uint8_t mode = 0;
    uint8_t rozaSlot = 0xFF;
    uint8_t externalSlot = 0xFF;
};

bool readLaunchState(LaunchState &state) {
    if (!initialized) return false;
    nvs_handle_t handle;
    if (nvs_open_from_partition(kPartition, kNamespace, NVS_READONLY, &handle) != ESP_OK) {
        return false;
    }
    const esp_err_t modeErr = nvs_get_u8(handle, kModeKey, &state.mode);
    const esp_err_t rozaErr = nvs_get_u8(handle, kRozaSlotKey, &state.rozaSlot);
    const esp_err_t externalErr = nvs_get_u8(handle, kExternalSlotKey, &state.externalSlot);
    nvs_close(handle);
    if (modeErr == ESP_ERR_NVS_NOT_FOUND) {
        state = LaunchState{};
        return true;
    }
    return modeErr == ESP_OK && rozaErr == ESP_OK && externalErr == ESP_OK;
}

bool writeMode(uint8_t mode) {
    if (!initialized) return false;
    nvs_handle_t handle;
    if (nvs_open_from_partition(kPartition, kNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    esp_err_t err = nvs_set_u8(handle, kModeKey, mode);
    if (err == ESP_OK) err = nvs_commit(handle);
    uint8_t verify = 0xFF;
    if (err == ESP_OK) err = nvs_get_u8(handle, kModeKey, &verify);
    nvs_close(handle);
    return err == ESP_OK && verify == mode;
}

bool otaSlot(const esp_partition_t *partition, uint8_t &slot) {
    if (!partition || partition->type != ESP_PARTITION_TYPE_APP ||
        partition->subtype < ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
        partition->subtype > ESP_PARTITION_SUBTYPE_APP_OTA_1) {
        return false;
    }
    slot = static_cast<uint8_t>(partition->subtype - ESP_PARTITION_SUBTYPE_APP_OTA_0);
    return true;
}
}  // namespace

bool appstationInit() {
    esp_err_t err = nvs_flash_init_partition(kPartition);
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // This partition is dedicated to AppStation; never erase the user's normal NVS.
        err = nvs_flash_erase_partition(kPartition);
        if (err == ESP_OK) err = nvs_flash_init_partition(kPartition);
    }
    initialized = (err == ESP_OK);
    return initialized;
}

bool appstationPrepareLaunch(const esp_partition_t *target) {
    if (!initialized) return false;

    const esp_partition_t *running = esp_ota_get_running_partition();
    uint8_t rozaSlot = 0xFF;
    uint8_t externalSlot = 0xFF;
    if (!otaSlot(running, rozaSlot) || !otaSlot(target, externalSlot) ||
        rozaSlot == externalSlot) {
        return false;
    }

    nvs_handle_t handle;
    if (nvs_open_from_partition(kPartition, kNamespace, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    esp_err_t err = nvs_set_u8(handle, kModeKey, kExternalMode);
    if (err == ESP_OK) err = nvs_set_u8(handle, kRozaSlotKey, rozaSlot);
    if (err == ESP_OK) err = nvs_set_u8(handle, kExternalSlotKey, externalSlot);
    if (err == ESP_OK) err = nvs_commit(handle);

    uint8_t mode = 0, storedRoza = 0xFF, storedExternal = 0xFF;
    if (err == ESP_OK) err = nvs_get_u8(handle, kModeKey, &mode);
    if (err == ESP_OK) err = nvs_get_u8(handle, kRozaSlotKey, &storedRoza);
    if (err == ESP_OK) err = nvs_get_u8(handle, kExternalSlotKey, &storedExternal);
    nvs_close(handle);

    if (err != ESP_OK || mode != kExternalMode ||
        storedRoza != rozaSlot || storedExternal != externalSlot) {
        writeMode(0);
        return false;
    }

    // Persist AppState before changing otadata: a reset between these operations
    // must still make the bootloader return to the known ROZA slot.
    if (esp_ota_set_boot_partition(target) != ESP_OK) {
        writeMode(0);
        return false;
    }
    return true;
}

bool appstationClearLaunchIfRunningRoza() {
    if (!initialized) return true;
    LaunchState state;
    if (!readLaunchState(state)) return false;
    if (state.mode != kExternalMode) return true;

    const esp_partition_t *running = esp_ota_get_running_partition();
    uint8_t runningSlot = 0xFF;
    if (!otaSlot(running, runningSlot) || runningSlot != state.rozaSlot) {
        return false;
    }

    const esp_partition_t *boot = esp_ota_get_boot_partition();
    if (!boot || boot->address != running->address) {
        if (esp_ota_set_boot_partition(running) != ESP_OK) return false;
        // The next boot confirms this ROZA slot through the existing OTA self-test.
        esp_restart();
    }

    return writeMode(0);
}
