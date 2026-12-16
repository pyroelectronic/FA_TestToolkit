#pragma once
#include "diagnostics.hpp"
#include "records.hpp"
#include "service.hpp"
#include <atomic>

namespace test {
struct Plan {
    unsigned slots{}, cycle_us{}, seconds{};
    int cycle_cpu{-1};
    bool verbose{};
    std::vector<Route> routes;
};

// Only the cycle thread touches records. Only the control thread owns CoE.
struct StreamTest {
    StreamTest(const Plan &p, Sdo &bus) : plan(p), sdo(bus), records(p.slots, p.routes) {}
    const Plan &plan;
    Sdo &sdo;
    Records records;
    std::atomic<bool> ready{}, broken{}, done{}, acquiring{};
    void control(const std::atomic<bool> &stop);
    bool report();

private:
    struct Job {
        Source src{};
        StreamStatus status{};
        bool attempted{}, started{}, stopped{};
    };
    Job jobs[8]{};
    uint32_t generation[8]{};
    Diagnostics before, after;
    bool complete{}, snapshots{};
};
} // namespace test
