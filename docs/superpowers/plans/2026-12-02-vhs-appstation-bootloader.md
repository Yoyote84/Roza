# РO3А — VHS AppStation Bootloader Implementation Plan

> **For agentic workers:** Native implementation in this session. Steps use checkbox syntax.

**Goal:** Add a testable ESP-IDF 5.5.6 bootloader prototype that preserves the two ROZA OTA slots, launches one third-party firmware at a time, and returns to ROZA after cold or abnormal resets.

**Architecture:** Reserve a dedicated 128 KiB NVS `appstate` partition at the end of 8 MiB Flash, reduce both OTA slots to 0x3E0000, and build a custom DIO bootloader from the exact ESP-IDF 5.5.6 source. The bootloader reads the AppStation marker with `nvs_bootloader_read()`; ordinary ROZA OTA rollback remains enabled when AppStation is inactive.

**Tech Stack:** ESP-IDF 5.5.6 bootloader C, Arduino-ESP32 3.3.13 application C++, PlatformIO, Python unittest, host-compiled C policy tests.

**Spec:** `firmware/docs/VHS_APPSTATION_BOOTLOADER_DESIGN.md`

## Global Constraints

- Target: ESP32-S3FN8, 8 MiB Flash, no PSRAM.
- Flash mode: DIO; do not copy SmartBoot's QIO bootloader settings.
- Keep `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`.
- Preserve existing NVS at 0x9000/0x5000 and PHY at 0xE000/0x1000.
- New OTA slots: 0x20000/0x3E0000 and 0x400000/0x3E0000.
- New AppState partition: 0x7E0000/0x20000.
- Never flash the physical Cardputer during CI.

## Review Focus

- Empty/uninitialized AppState partition must fall back to standard ESP-IDF boot selection.
- An external image in NEW must receive its first normal pending-verify boot.
- An external image in PENDING_VERIFY must be promoted only for whitelisted continuation resets.
- Power-on, watchdog, panic, brownout and unknown resets must select ROZA.
- An interrupted otadata write must leave the previous valid copy intact.

---

### Task 1: Pure boot policy and tests

**Files:**
- Create: `firmware/bootloader/bootloader_components/main/appstation_boot_policy.h`
- Create: `firmware/bootloader/bootloader_components/main/appstation_boot_policy.c`
- Test: `firmware/tools/appstation_boot_policy_test.cpp`

**Interfaces:**
- `appstation_boot_decide(const appstation_boot_input_t*) -> appstation_boot_decision_t`
- `appstation_next_ota_seq(uint32_t current_seq, uint8_t slot, uint8_t slot_count) -> uint32_t`

- [ ] Add host tests for inactive mode, external NEW/PENDING/VALID, power-on, watchdog, selected ROZA slot, invalid slot values, and OTA sequence mapping.
- [ ] Run the test before implementation and verify the missing-policy failure.
- [ ] Implement the pure policy without ESP-IDF dependencies.
- [ ] Compile with `g++ -std=c++17 -Wall -Wextra -Werror` and run the test.

### Task 2: AppState partition and application API

**Files:**
- Modify: `firmware/partitions_8MB.csv`
- Modify: `firmware/src/main.cpp`
- Create: `firmware/src/appstation_state.h`
- Create: `firmware/src/appstation_state.cpp`

**Interfaces:**
- `bool appstationInit()`
- `bool appstationPrepareLaunch(const esp_partition_t *target)`
- `bool appstationClearLaunchIfRunningRoza()`

- [ ] Add the 128 KiB `appstate` NVS partition and symmetrically resize OTA slots.
- [ ] Implement dedicated NVS initialization and read-back verification.
- [ ] Persist `mode`, `roza_slot`, and `external_slot` before selecting the third-party slot.
- [ ] On ROZA recovery, repair boot selection if necessary, then clear the AppState marker only after the ROZA slot is selected.
- [ ] Call AppState initialization early in `setup()` and recovery cleanup after the startup self-test.

### Task 3: Custom bootloader based on ESP-IDF 5.5.6

**Files:**
- Create: `firmware/bootloader/CMakeLists.txt`
- Create: `firmware/bootloader/sdkconfig.defaults`
- Create: `firmware/bootloader/bootloader_components/main/CMakeLists.txt`
- Create: `firmware/bootloader/bootloader_components/main/bootloader_start.c`
- Create: `firmware/bootloader/bootloader_components/main/appstation_bootloader.c`
- Create: `firmware/bootloader/bootloader_components/main/appstation_bootloader.h`

**Interfaces:**
- `int appstation_bootloader_select(const bootloader_state_t *bs, soc_reset_reason_t reset_reason)`
- Return `APPSTATION_NO_OVERRIDE` when standard ESP-IDF selection must run; otherwise return the OTA slot index to boot.

- [ ] Copy the unmodified ESP-IDF v5.5.6 second-stage startup source and add the AppStation selection hook.
- [ ] Read the dedicated `appstate` NVS partition through `nvs_bootloader_read()`.
- [ ] Read both otadata copies, choose the active valid entry, and map its sequence to the selected OTA slot.
- [ ] Continue an external slot only for software, deep-sleep, and USB resets; promote PENDING_VERIFY using a new otadata copy.
- [ ] Force the ROZA slot on cold/abnormal resets; write the inactive otadata sector first and verify it before relying on it.
- [ ] Keep default ESP-IDF rollback behavior unchanged when AppState is inactive or unreadable.

### Task 4: Build, package and regression checks

**Files:**
- Modify: `firmware/platformio.ini` only if required by the custom build integration.
- Modify: `firmware/tools/package_flash.py`
- Modify: `firmware/tools/package_flash_test.py`
- Modify: `firmware/tools/ota_security_test.py`
- Modify: `firmware/src/ota_update.cpp`
- Modify: `.github/workflows/roza_esp32s3.yml`
- Create: `.github/workflows/vhs_appstation_bootloader.yml` if branch-specific CI is required.
- Modify: `firmware/docs/UPDATE_SAFETY.md`

- [ ] Update exact partition-layout assertions and OTA maximum size to 0x3E0000.
- [ ] Build the custom bootloader in an ESP-IDF v5.5.6 container with ESP32-S3/DIO settings.
- [ ] Assert the custom bootloader binary is no larger than 0x8000.
- [ ] Replace the stock bootloader in the generated migration package with the custom bootloader.
- [ ] Run all existing firmware regression suites and package safety tests.
- [ ] Build the complete migration package and publish it as a CI artifact only.

## Verification Commands

- `g++ -std=c++17 -Wall -Wextra -Werror firmware/bootloader/bootloader_components/main/appstation_boot_policy.c firmware/tools/appstation_boot_policy_test.cpp -o /tmp/appstation-policy && /tmp/appstation-policy`
- `python firmware/tools/package_flash_test.py`
- `python firmware/tools/ota_security_test.py`
- `platformio run -e cardputer-adv`
- PlatformIO bootloader: `pio run -d firmware/bootloader -e bootloader`
- Bootloader size: `test "$(stat -c%s bootloader/build/bootloader/bootloader.bin)" -le 32768`
