#pragma once

#include <cstdint>
#include <vector>

namespace test {

struct Route;

struct Records {
    Records(unsigned slots, const std::vector<Route> &routes);
    // Called only by the cycle thread, from OP through orderly STOP.
    void consume(const uint8_t *const *data, int64_t acquisition_ns, int64_t send_ns);

    // Compare with the control thread's ROUTE, descriptor and active STATUS
    // after joining the cycle thread. No shared mutable state during capture.
    void expect(unsigned slot, uint32_t route_generation, uint32_t sensor_generation,
                unsigned block_samples, unsigned bytes_per_sample, uint32_t session,
                uint32_t rate_mhz);
    unsigned received(unsigned slot) const { return slots_[slot].records; }
    unsigned restart_slots() const { return restarts_; }
    bool report(bool verbose) const;

private:
    struct Slot {
        unsigned group{8}, records{}, empty{}, repeats{}, errors{};
        uint32_t route{}, sensor{}, sequence{}, quality{};
        const char *error{};
        uint32_t error_quality{}, error_sequence{};
        unsigned resource_cycles{}, window_faults{}, pending_restart{};
        int64_t preceding[4]{};
        alignas(8) uint8_t last[256]{};
        void fail(const char *reason);
    };
    struct Group {
        unsigned port{}, id{}, mask{}, last_slot{}, inferred_block{};
        unsigned transfers{}, fragments{}, striped_cycles{}, gaps{}, unknown{}, overruns{}, transport{};
        uint64_t records{}, samples{}, first{}, missing{}, gap_samples{};
        uint64_t timed_samples{}, timed_records{};
        int64_t first_arrival{}, last_arrival{}, max_interval{};
        uint32_t rate_mhz{}, block_samples{};
        int low[3]{32767,32767,32767}, high[3]{-32768,-32768,-32768};
    };
    unsigned count_, groups_{}, restarts_{};
    int64_t start_{}, end_{};
    int64_t previous_send_{}, intervals_[4]{};
    Slot slots_[8]{};
    Group sources_[8]{};
};

} // namespace test
