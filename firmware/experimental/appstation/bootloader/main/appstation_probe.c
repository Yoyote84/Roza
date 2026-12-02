// Minimal application required by the standalone ESP-IDF/PlatformIO project.
// This image is only a build scaffold; it is not a user-facing firmware.
#include "esp_system.h"

void app_main(void)
{
    // Intentionally empty. The artifact of interest is the second-stage
    // bootloader; no application image is ever flashed by this prototype.
}
