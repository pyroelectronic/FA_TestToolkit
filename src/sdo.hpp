#pragma once

#include <ecrt.h>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace test {
struct Route {
    unsigned port, id, mask;
};

// Blocking CoE calls are confined to setup, the control thread and teardown.
struct Sdo {
    ec_master_t *master;
    uint16_t position;
    std::vector<uint8_t> read(uint16_t index, uint8_t sub);
    uint8_t u8(uint16_t index, uint8_t sub);
    uint16_t u16(uint16_t index, uint8_t sub);
    uint32_t u32(uint16_t index, uint8_t sub);
    uint64_t u64(uint16_t index, uint8_t sub);
    void write(uint16_t index, uint8_t sub, const void *data, std::size_t size);
    void put8(uint16_t index, uint8_t sub, uint8_t value);
    void put16(uint16_t index, uint8_t sub, uint16_t value);
    void put32(uint16_t index, uint8_t sub, uint32_t value);
};
} // namespace test
