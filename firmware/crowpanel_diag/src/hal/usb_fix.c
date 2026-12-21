/*
 * Used by both firmwares, crowpanel_diag and main.
 *
 * Keeps TinyUSB 0.18.0 (Pico SDK 2.3.1) from stopping the device while the
 * computer sets up the USB connection.
 *
 * When the host starts a control request over before the previous one has ended,
 * dcd_rp2040.c drops the old transfer on endpoint 0. Its completion can still
 * arrive afterwards, and hw_endpoint_xfer_continue() answers it with
 *   panic("Can't continue xfer on inactive ep %02X")
 * which stops both the program and USB for ever. Seen on CrowPanel
 * DF63407143733134 behind a USB hub in 7 % of the starts, as a dark board without
 * USB, because it happens while the display is being set up.
 *
 * A completion of a dropped transfer means nothing, so it is ignored here: "not
 * finished" is returned and no event is raised. The linker puts this function in
 * front of the original one (--wrap, see CMakeLists.txt), the SDK is not changed.
 * Same case upstream: https://github.com/hathach/tinyusb/pull/4684. Look at this
 * file again when the SDK is updated.
 */
#include "tusb_option.h"
#include "rp2040_usb.h"

volatile uint32_t g_usb_stale; /* ignored completions; the main firmware shows it with "boot" */

bool __real_hw_endpoint_xfer_continue(struct hw_endpoint *ep);
bool __wrap_hw_endpoint_xfer_continue(struct hw_endpoint *ep);
bool __not_in_flash_func(__wrap_hw_endpoint_xfer_continue)(struct hw_endpoint *ep)
{
    if (!ep->active) {
        g_usb_stale++;
        return false;
    }
    return __real_hw_endpoint_xfer_continue(ep);
}
