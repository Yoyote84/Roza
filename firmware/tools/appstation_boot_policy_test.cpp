#include "../bootloader/bootloader_components/main/appstation_boot_policy.h"
#include <cassert>

static appstation_boot_input_t input() {
    appstation_boot_input_t v{};
    v.enabled = 1;
    v.slot_count = 2;
    v.roza_slot = 0;
    v.external_slot = 1;
    v.selected_slot = 1;
    v.reset_class = APPSTATION_RESET_CONTINUE;
    v.ota_state = APPSTATION_OTA_PENDING_VERIFY;
    return v;
}

int main() {
    auto v = input();
    auto d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_EXTERNAL && d.promote_external_to_valid);

    v = input(); v.reset_class = APPSTATION_RESET_RECOVER;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_ROZA);

    v = input(); v.selected_slot = v.roza_slot;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_ROZA);

    v = input(); v.enabled = 0;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_NORMAL_OTA);

    v = input(); v.ota_state = APPSTATION_OTA_ABORTED;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_ROZA);

    v = input(); v.ota_state = APPSTATION_OTA_NEW;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_EXTERNAL && !d.promote_external_to_valid);

    v = input(); v.external_slot = 2;
    d = appstation_boot_decide(&v);
    assert(d.action == APPSTATION_BOOT_ROZA);

    assert(appstation_next_ota_seq(10, 0, 2) == 11);
    assert(appstation_next_ota_seq(10, 1, 2) == 12);
    assert(appstation_next_ota_seq(11, 0, 2) == 13);
    assert(appstation_next_ota_seq(0xFFFFFFFEu, 0, 2) == 0xFFFFFFFFu);
    assert(appstation_next_ota_seq(10, 2, 2) == 0);

    assert(appstation_classify_reset_reason(0x03) == APPSTATION_RESET_CONTINUE);
    assert(appstation_classify_reset_reason(0x05) == APPSTATION_RESET_CONTINUE);
    assert(appstation_classify_reset_reason(0x0C) == APPSTATION_RESET_CONTINUE);
    assert(appstation_classify_reset_reason(0x15) == APPSTATION_RESET_CONTINUE);
    assert(appstation_classify_reset_reason(0x16) == APPSTATION_RESET_CONTINUE);
    assert(appstation_classify_reset_reason(0x01) == APPSTATION_RESET_RECOVER);
    assert(appstation_classify_reset_reason(0x07) == APPSTATION_RESET_RECOVER);
    assert(appstation_classify_reset_reason(0x0F) == APPSTATION_RESET_RECOVER);
    assert(appstation_classify_reset_reason(0xFF) == APPSTATION_RESET_RECOVER);
    return 0;
}
