#include "appstation_boot_policy.h"

appstation_boot_decision_t appstation_boot_decide(const appstation_boot_input_t *input)
{
    appstation_boot_decision_t decision = { APPSTATION_BOOT_NORMAL_OTA, 0 };
    if (input == 0 || input->enabled == 0 || input->slot_count < 2) {
        return decision;
    }
    if (input->roza_slot >= input->slot_count) {
        return decision;
    }
    if (input->external_slot >= input->slot_count ||
        input->external_slot == input->roza_slot) {
        decision.action = APPSTATION_BOOT_ROZA;
        return decision;
    }
    if (input->selected_slot != input->external_slot ||
        input->reset_class != APPSTATION_RESET_CONTINUE ||
        input->ota_state == APPSTATION_OTA_INVALID ||
        input->ota_state == APPSTATION_OTA_ABORTED) {
        decision.action = APPSTATION_BOOT_ROZA;
        return decision;
    }
    decision.action = APPSTATION_BOOT_EXTERNAL;
    decision.promote_external_to_valid =
        input->ota_state == APPSTATION_OTA_PENDING_VERIFY ? 1 : 0;
    return decision;
}

uint32_t appstation_next_ota_seq(uint32_t current_seq, uint8_t slot, uint8_t slot_count)
{
    if (slot_count == 0 || slot >= slot_count) {
        return 0;
    }
    uint32_t candidate = current_seq + 1U;
    for (uint8_t tries = 0; tries < slot_count; ++tries, ++candidate) {
        if (((candidate - 1U) % slot_count) == slot) {
            return candidate;
        }
    }
    return 0;
}
