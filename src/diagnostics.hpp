#pragma once

#include "sdo.hpp"
#include <array>

namespace test {

struct Diagnostics {
    // Capture with the routes intact, before START and after STOP.
    void capture(Sdo &, unsigned slots, const std::vector<Route> &routes);
    bool live(Sdo &) const;
    bool report(const Diagnostics &before, unsigned restart_slots = 0) const;
    unsigned published(unsigned slot) const { return slots.at(slot).published; }

private:
    struct Link {
        unsigned baud{}, state{}, jobs{}, max_response{}, max_capture{}, max_scheduler{};
        std::array<uint32_t, 7> errors{};
    };
    struct Slot {
        unsigned mask{}, generation{}, published{};
    };
    struct Group {
        Route route;
        unsigned first_slot, high_water, received, gaps, unknown, overruns;
        uint64_t lost;
    };
    std::array<Link, 2> ports{};
    std::vector<Slot> slots;
    std::vector<Group> groups;
};

} // namespace test
