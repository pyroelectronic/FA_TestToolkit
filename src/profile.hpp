#pragma once
#include "sdo.hpp"

namespace test {
// Saved volatile PREOP values for one invocation.
struct Profile {
    unsigned previous_slots{};
    uint16_t output{}, input{}, measure{};
    uint32_t cycle{}, guard{};
    bool changed{};

    void setup(Sdo &, unsigned slots, unsigned cycle_us);
    void restore(Sdo &);
};

unsigned register_tx(Sdo &, ec_slave_config_t *, ec_domain_t *, unsigned slots, unsigned *offsets);
void verify_assignment(Sdo &, unsigned slots);
void qualify(Sdo &, unsigned cycle_us, bool measure);
} // namespace test
