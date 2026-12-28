#pragma once

#include <StarfieldDualSense/DualSenseReports.h>

#include <cstddef>
#include <cstdint>

namespace sds
{
    struct UsbWriteCompletion
    {
        ControllerType model;
        std::uint8_t reportId;
        std::size_t advertised;
        std::size_t requested;
        std::size_t written;
        bool succeeded;
        bool wine;

        [[nodiscard]] constexpr bool accepted() const noexcept
        {
            if (!succeeded) return false;
            if (written == requested) return true;

            // Wine's hidclass can subtract the report ID from a successful
            // numbered write. Never change the bytes sent to the device.
            // See ValveSoftware/wine, dlls/hidclass.sys/device.c:
            // hid_device_xfer_report (padding) and xfer_completion.
            if (!wine || reportId != 0x02 || advertised != requested) return false;
            const bool knownSize =
                (model == ControllerType::DualSense && requested == kDualSenseUsbOutputReportSize) ||
                (model == ControllerType::DualSenseEdge && requested == 64);
            return knownSize && written == requested - 1;
        }
    };
}
