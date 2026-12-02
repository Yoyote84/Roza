#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    APPSTATION_RESET_CONTINUE = 0,
    APPSTATION_RESET_RECOVER = 1
} appstation_reset_class_t;

typedef enum {
    APPSTATION_OTA_NEW = 0,
    APPSTATION_OTA_PENDING_VERIFY = 1,
    APPSTATION_OTA_VALID = 2,
    APPSTATION_OTA_INVALID = 3,
    APPSTATION_OTA_ABORTED = 4,
    APPSTATION_OTA_UNDEFINED = 5
} appstation_ota_state_t;

typedef enum {
    APPSTATION_BOOT_NORMAL_OTA = 0,
    APPSTATION_BOOT_EXTERNAL = 1,
    APPSTATION_BOOT_ROZA = 2
} appstation_boot_action_t;

typedef struct {
    uint8_t enabled;
    uint8_t selected_slot;
    uint8_t roza_slot;
    uint8_t external_slot;
    uint8_t slot_count;
    appstation_reset_class_t reset_class;
    appstation_ota_state_t ota_state;
} appstation_boot_input_t;

typedef struct {
    appstation_boot_action_t action;
    uint8_t promote_external_to_valid;
} appstation_boot_decision_t;

appstation_boot_decision_t appstation_boot_decide(const appstation_boot_input_t *input);
appstation_reset_class_t appstation_classify_reset_reason(uint32_t reset_reason);
uint32_t appstation_next_ota_seq(uint32_t current_seq, uint8_t slot, uint8_t slot_count);

#ifdef __cplusplus
}
#endif
