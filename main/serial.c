// USB serial link to the PC through the ESP32-S3's built-in USB Serial/JTAG port, using ESP-IDF's
// usb_serial_jtag driver: buffered output for logs and the diagnostic stream, single-key input.

#include "serial.h"

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"

void serial_init(void)
{
    // A real driver (instead of the boot-time default) gives buffered output,
    // fast enough for the raw sample stream, and lets us read keys.
    usb_serial_jtag_driver_config_t cfg = {
        .tx_buffer_size = 4096,
        .rx_buffer_size = 256,
    };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    usb_serial_jtag_vfs_use_driver();
}

int serial_getkey(void)
{
    char c;
    return usb_serial_jtag_read_bytes(&c, 1, 0) == 1 ? c : -1;
}

bool serial_write(const char *text, size_t len)
{
    // One call for the whole block: much cheaper than printf's per-character path.
    int sent = usb_serial_jtag_write_bytes(text, len, pdMS_TO_TICKS(50));
    return sent == (int)len;
}
