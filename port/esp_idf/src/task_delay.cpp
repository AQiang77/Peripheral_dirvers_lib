#include <pdl/ports/esp_idf/task_delay.hpp>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace pdl::esp_idf
{
void TaskDelay::delayMilliseconds(std::uint32_t milliseconds)
{
    if (milliseconds == 0U)
        return;

    TickType_t ticks = pdMS_TO_TICKS(milliseconds);
    if (ticks == 0)
        ticks = 1;
    vTaskDelay(ticks);
}
}
