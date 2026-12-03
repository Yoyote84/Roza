#include <stdio.h>
#include "esp_system.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/*
 * Minimal build-time test image. Hardware reset-path validation is a separate
 * acceptance gate and must be performed on a Cardputer ADV before flashing.
 */
void app_main(void)
{
    printf("ROZA AppStation bootloader prototype / ESP-IDF 5.5.6\n");
    printf("Reset reason: %d\n", (int)esp_reset_reason());
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
