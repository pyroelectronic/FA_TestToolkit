#pragma once

#include <array>
#include <cstdint>
#include <iterator>

namespace ec100 {

// EC100 V0.4.0, firmware/src/slave_stack/{ecat_def.h,sample_appObjects.h}
// and lan9255/Friedrich_Automation_SensorBox_EC100.xml.
inline constexpr std::uint32_t vendor_id = 0x0000125f;
inline constexpr std::uint32_t product_code = 0x00000100;
inline constexpr std::uint32_t revision = 0x00000001;

struct Entry {
    std::uint16_t index;
    std::uint8_t subindex;
    std::uint8_t bits;
};

struct Pdo {
    std::uint16_t index;
    const Entry *entries;
    unsigned int count;
};

inline constexpr Entry trigger[] = {{0x7010, 1, 32}};
inline constexpr Entry counter[] = {{0x6000, 1, 32}};

// Both ports map subindices 1..23 consecutively. Only status and flags are 16-bit.
constexpr std::array<Entry, 23> sensor_entries(std::uint16_t index) {
    std::array<Entry, 23> entries{};
    for (std::uint8_t sub = 1; sub <= entries.size(); ++sub) {
        const std::uint8_t bits = (sub == 2 || sub == 3) ? 16 : 32;
        entries[sub - 1] = {index, sub, bits};
    }
    return entries;
}

inline constexpr auto port1 = sensor_entries(0x6001);
inline constexpr auto port2 = sensor_entries(0x6011);
inline constexpr Entry local_io[] = {
    {0x6020, 5, 32}, {0x6020, 6, 32}, {0x6020, 7, 32}, {0x6020, 8, 32},
    {0x6020, 3, 32}, {0x6020, 4, 32}, {0x6020, 2, 32},
    {0x6020, 10, 8}, {0x6020, 11, 8},
    {0x6020, 12, 1}, {0x6020, 13, 1}, {0x6020, 14, 1},
    {0, 0, 13}, // Padding after the three digital input bits.
};

// Startup assignments 0x1C12 (SM2) and 0x1C13 (SM3), see FA_CoE_Initialize.
inline constexpr Pdo rx[] = {{0x1601, trigger, std::size(trigger)}};
inline constexpr Pdo tx[] = {
    {0x1a00, counter, std::size(counter)},
    {0x1a10, port1.data(), port1.size()},
    {0x1a11, port2.data(), port2.size()},
    {0x1a12, local_io, std::size(local_io)},
};

} // namespace ec100
