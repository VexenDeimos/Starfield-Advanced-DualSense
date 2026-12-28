#include <StarfieldDualSense/UsbWriteCompletion.h>

#include <cstdlib>
#include <iostream>

int main()
{
    using sds::ControllerType;
    using sds::UsbWriteCompletion;
    constexpr auto standard = ControllerType::DualSense;
    constexpr auto edge = ControllerType::DualSenseEdge;

    // Include failed completions with apparently valid byte counts. Check the
    // whole range around both lengths, including Edge padding and overshoots.
    unsigned checks = 0;
    for (auto model : {standard, edge}) {
        const unsigned length = model == standard ? 48 : 64;
        for (bool wine : {false, true}) {
            for (bool success : {false, true}) {
                for (unsigned written = 0; written <= 65; ++written) {
                    const UsbWriteCompletion result{
                        model, 0x02, length, length, written, success, wine
                    };
                    const bool expected = success && (written == length ||
                        (wine && written == (model == standard ? 47u : 63u)));
                    if (result.accepted() != expected) {
                        std::cerr << "FAIL requested=" << length << " written=" << written
                                  << " success=" << success << " wine=" << wine << '\n';
                        return EXIT_FAILURE;
                    }
                    ++checks;
                }
            }
        }
    }

    for (const auto& mismatch : {
        UsbWriteCompletion{standard, 0x00, 48, 48, 47, true, true},
        UsbWriteCompletion{standard, 0x31, 48, 48, 47, true, true},
        UsbWriteCompletion{standard, 0x02,  0, 48, 47, true, true},
        UsbWriteCompletion{standard, 0x02, 47, 48, 47, true, true},
        UsbWriteCompletion{standard, 0x02, 48, 64, 63, true, true},
        UsbWriteCompletion{standard, 0x02, 64, 64, 63, true, true},
        UsbWriteCompletion{edge,     0x02, 48, 48, 47, true, true},
        UsbWriteCompletion{edge,     0x02, 64, 48, 47, true, true},
        UsbWriteCompletion{edge,     0x02, 78, 78, 77, true, true},
        UsbWriteCompletion{ControllerType::Unknown, 0x02, 48, 48, 47, true, true}
    }) {
        if (mismatch.accepted()) {
            std::cerr << "FAIL unexpected report, model or descriptor length accepted\n";
            return EXIT_FAILURE;
        }
        ++checks;
    }
    std::cout << "PASS USB write completions (" << checks << " checks)\n";
    return EXIT_SUCCESS;
}
