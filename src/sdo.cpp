#include "sdo.hpp"
#include <cstdio>
#include <stdexcept>

namespace test {
namespace {
[[noreturn]] void error(const char *action, uint16_t index, uint8_t sub, int rc, uint32_t abort) {
    char message[128];
    std::snprintf(message, sizeof(message), "CoE %s 0x%04x:%02x rc=%d abort=0x%08x",
                  action, index, sub, rc, abort);
    throw std::runtime_error(message);
}

template<class T>
T scalar(Sdo &sdo, uint16_t index, uint8_t sub) {
    auto data = sdo.read(index, sub);
    if (data.size() != sizeof(T)) error("wrong size", index, sub, data.size(), 0);
    T value = 0;
    for (unsigned i = 0; i < sizeof(T); ++i) value |= T(data[i]) << (8 * i);
    return value;
}
}

std::vector<uint8_t> Sdo::read(uint16_t index, uint8_t sub) {
    std::vector<uint8_t> data(256);
    uint32_t abort = 0;
    size_t size = 0;
    int rc = ecrt_master_sdo_upload(master, position, index, sub, data.data(), data.size(),
                                    &size, &abort);
    if (rc) error("upload", index, sub, rc, abort);
    data.resize(size);
    return data;
}

uint8_t Sdo::u8(uint16_t i, uint8_t s) { return scalar<uint8_t>(*this, i, s); }
uint16_t Sdo::u16(uint16_t i, uint8_t s) { return scalar<uint16_t>(*this, i, s); }
uint32_t Sdo::u32(uint16_t i, uint8_t s) { return scalar<uint32_t>(*this, i, s); }
uint64_t Sdo::u64(uint16_t i, uint8_t s) { return scalar<uint64_t>(*this, i, s); }

void Sdo::write(uint16_t i, uint8_t s, const void *data, size_t size) {
    uint32_t abort = 0;
    int rc = ecrt_master_sdo_download(master, position, i, s, static_cast<const uint8_t *>(data),
                                      size, &abort);
    if (rc) error("download", i, s, rc, abort);
}

void Sdo::put8(uint16_t i, uint8_t s, uint8_t value) { write(i, s, &value, 1); }
void Sdo::put16(uint16_t i, uint8_t s, uint16_t value) {
    uint16_t data{};
    EC_WRITE_U16(&data, value);
    write(i, s, &data, sizeof(data));
}
void Sdo::put32(uint16_t i, uint8_t s, uint32_t value) {
    uint32_t data{};
    EC_WRITE_U32(&data, value);
    write(i, s, &data, sizeof(data));
}
} // namespace test
