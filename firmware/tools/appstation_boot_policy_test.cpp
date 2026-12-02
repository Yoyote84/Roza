#include <cassert>
#include "../experimental/appstation/appstation_boot_policy.h"

int main() {
    // Cold power-on: return to the sole known ROZA manager.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, 1, false, 0, 1) == 0);

    // A selected ROZA OTA image must remain selected even while pending verification.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, 1, true, 0, 1) == 1);

    // Software and watchdog resets keep the third-party firmware running.
    assert(appstation_choose_boot_index(APPSTATION_RESET_OTHER, 1, false, 0, 1) == 1);

    // Deep-sleep wake is left to the ESP-IDF deep-sleep boot path.
    assert(appstation_choose_boot_index(APPSTATION_RESET_DEEP_SLEEP, 1, false, 0, 1) == 1);

    // USB reset is a warm reset, not a cold power-on.
    assert(appstation_choose_boot_index(APPSTATION_RESET_OTHER, 1, false, 0, 1) == 1);

    // Without a manager image, never guess another partition.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, 1, false, -1, 0) == 1);

    // An ambiguous pair of manager images is not safe to guess between.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, 1, false, 0, 2) == 1);

    // A manager stays selected even if another manager-shaped image is present.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, 1, true, 0, 2) == 1);

    // With no factory app, ESP-IDF's factory fallback can still recover to the sole manager.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, -1, false, 0, 1) == 0);

    // If the manager is missing, keep the factory fallback rather than guessing.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, -1, false, -1, 0) == -1);

    // A genuinely invalid selection and the ESP-IDF test slot remain untouched.
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, -99, false, 0, 1) == -99);
    assert(appstation_choose_boot_index(APPSTATION_RESET_POWER_ON, -2, false, 0, 1) == -2);

    return 0;
}
