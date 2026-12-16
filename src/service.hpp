#pragma once

#include <cstdint>

namespace test {

struct Sdo;

struct Source {
    uint8_t port{}, id{}, type{}, format{}, channels{};
    uint16_t block_samples{}, bytes_per_sample{};
    uint32_t rate_hz{}, sensor_generation{}, descriptor_generation{};
};

struct StreamStatus {
    bool active{};
    uint32_t session{}, rate_mhz{}, period_ns{}, available{}, capacity{}, overruns{};
};

// Synchronous on the control thread only. The bus must keep cycling independently.
struct Service {
    explicit Service(Sdo &bus) : sdo(bus) {}
    Source describe(uint8_t port, uint8_t id);
    void route(const Source &, uint8_t slot, uint32_t &generation);
    void unroute(const Source &, uint8_t slot, uint32_t route_generation);
    void start(const Source &);
    void stop(const Source &);
    StreamStatus status(const Source &);

private:
    Sdo &sdo;
};

} // namespace test
