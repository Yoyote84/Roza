#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Build-only app target. The flash artifact is the custom second-stage
 * bootloader at .pio/build/bootloader/bootloader.bin. */
void app_main(void)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
