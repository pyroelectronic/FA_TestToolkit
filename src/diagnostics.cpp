#include "diagnostics.hpp"

#include <cstdio>
#include <limits>
#include <stdexcept>

namespace test {
namespace {

// fa_stream.c saturates its counters. Never interpret a reset as unsigned growth.
template<class T>
void counter(const char *name, T start, T end, bool &ok) {
    std::printf(" %s=%llu", name, static_cast<unsigned long long>(end));
    if (end < start || end == std::numeric_limits<T>::max()) {
        std::printf("(%s from %llu)", end < start ? "reset/wrap" : "saturated",
                    static_cast<unsigned long long>(start));
        ok = false;
    } else {
        std::printf("(+%llu)", static_cast<unsigned long long>(end - start));
    }
}

bool check_masks(Sdo &sdo, unsigned port, unsigned expected) {
    const uint16_t link = port == 1 ? 0xa002 : 0xa012;
    const auto active = sdo.u32(link, 6), unknown = sdo.u32(link, 7);
    const bool ok = active == expected && !unknown;
    if (expected || !ok)
        std::printf("P%u 0x%04x active=0x%x expected=0x%x unknown=0x%x\n",
                    port, link, active, expected, unknown);
    return ok;
}

} // namespace

void Diagnostics::capture(Sdo &sdo, unsigned count, const std::vector<Route> &routes) {
    if (count > 8) throw std::runtime_error("invalid EC100 slot count");
    slots.assign(count, {});
    groups.clear();
    for (unsigned i = 0; i < ports.size(); ++i) {
        if (!check_masks(sdo, i + 1, 0))
            throw std::runtime_error("active or unresolved stream at stopped snapshot");
        const uint16_t sensor = i == 0 ? 0xa000 : 0xa010, link = sensor + 2;
        auto &p = ports[i];
        p.baud = sdo.u32(link, 1);
        p.state = sdo.u8(link, 3);
        p.errors = {sdo.u32(sensor, 7), sdo.u32(sensor, 8), sdo.u32(sensor, 9),
                    sdo.u32(link, 5), sdo.u32(link, 8), sdo.u32(link, 9), sdo.u32(link, 10)};
        p.max_response = sdo.u32(link, 11);
        p.max_capture = sdo.u32(link, 12);
        p.jobs = sdo.u32(link, 13);
        p.max_scheduler = sdo.u32(link, 14);
    }
    // FA_Stream_GetSlotDiagnosis exposes the same source counters on every
    // slot in a group. Only PublishedRecords is counted separately per slot.
    for (auto r : routes) {
        if (r.port < 1 || r.port > 2 || !r.mask || r.mask >= (1u << count))
            throw std::runtime_error("invalid EC100 route");
        unsigned first = count;
        for (unsigned i = 0; i < count; ++i) {
            if (!(r.mask & (1u << i))) continue;
            if (slots[i].mask) throw std::runtime_error("overlapping EC100 routes");
            slots[i].mask = r.mask;
            if (first == count) first = i;
        }
        const auto d = uint16_t(0xa100 + first);
        groups.push_back({r, first, sdo.u16(d, 5), sdo.u32(d, 6), sdo.u32(d, 7),
                          sdo.u32(d, 9), sdo.u32(d, 10), sdo.u64(d, 8)});
    }
    for (unsigned i = 0; i < count; ++i) {
        auto &slot = slots[i];
        const auto routing = uint16_t(0x8200 + i), d = uint16_t(0xa100 + i);
        const auto mask = sdo.u8(routing, 8), state = sdo.u8(routing, 9);
        const auto quality = sdo.u32(uint16_t(0x6100 + i), 1);
        // PDO_ASSIGNED, plus ROUTED and SOURCE_ONLINE for a bound source.
        // Keep the post-rejection counters even when the last failed START
        // still sets RESOURCE_FAULT. The service and record checks fail the run.
        const bool rejected = slot.mask && quality == 0x407 && sdo.u16(d, 2) == 0x12 &&
                              sdo.u8(routing, 3) == 4;
        if (state || mask != slot.mask || (!rejected && quality != (slot.mask ? 7u : 2u))) {
            std::fprintf(stderr, "slot=%u streamState=%u group=0x%x expected=0x%x"
                         " quality=0x%x lastResult=0x%04x\n",
                         i, state, mask, slot.mask, quality, sdo.u16(d, 2));
            throw std::runtime_error("unexpected EC100 stopped slot state");
        }
        slot.generation = sdo.u32(routing, 4);
        slot.published = sdo.u32(d, 3);
    }
}

bool Diagnostics::live(Sdo &sdo) const {
    bool ok = true;
    std::array<unsigned, 2> expected{};
    for (const auto &g : groups) {
        const Route r = g.route;
        // Physical port masks cover IDs 0..31 only.
        if (r.id < 32) expected[r.port - 1] |= 1u << r.id;
        const auto d = uint16_t(0xa100 + g.first_slot);
        const auto state = sdo.u8(uint16_t(0x8200 + g.first_slot), 3);
        const auto quality = sdo.u32(d, 1);
        const auto result = sdo.u16(d, 2), level = sdo.u16(d, 4);
        std::printf("P%u id=%u slots=0x%02x routeState=%u quality=0x%03x"
                    " lastResult=0x%04x%s queue=%u/32\n", r.port, r.id, r.mask, state,
                    quality, result, result == 0x12 ? " RESOURCE_LIMIT" : "", level);
        // RUNNING, assigned/online/active, no overrun, transport or resource fault.
        ok &= state == 2 && (quality & 0x70f) == 0x0f && !result && level <= 32;
    }
    for (unsigned i = 0; i < expected.size(); ++i)
        if (expected[i]) ok &= check_masks(sdo, i + 1, expected[i]);
    return ok;
}

bool Diagnostics::report(const Diagnostics &before, unsigned restart_slots) const {
    if (slots.size() != before.slots.size() || groups.size() != before.groups.size())
        throw std::runtime_error("incompatible EC100 diagnostic snapshots");
    bool ok = true;
    for (unsigned i = 0; i < slots.size(); ++i) {
        const auto &a = before.slots[i], &b = slots[i];
        std::printf("slot=%u mask=0x%02x routeGeneration=%u->%u", i, b.mask, a.generation, b.generation);
        counter("published", a.published, b.published, ok);
        std::printf("\n");
        ok &= a.mask == b.mask && a.generation == b.generation && (b.mask || a.published == b.published);
    }
    for (unsigned i = 0; i < groups.size(); ++i) {
        const auto &a = before.groups[i], &b = groups[i];
        const auto &r = b.route;
        const unsigned restart = (restart_slots & r.mask) != 0;
        std::printf("P%u id=%u slots=0x%02x queueHigh=%u->%u restart=%u",
                    r.port, r.id, r.mask, a.high_water, b.high_water, restart);
        counter("rxBlocks", a.received, b.received, ok);
        counter("gaps", a.gaps, b.gaps, ok);
        counter("unknownGaps", a.unknown, b.unknown, ok);
        counter("lostSamples", a.lost, b.lost, ok);
        counter("overruns", a.overruns, b.overruns, ok);
        std::printf("\n");
        // FS_Receive marks one unknown gap on the first STREAM_RESTART block.
        // Allow this only when the cyclic decoder observed that exact marker.
        ok &= r.port == a.route.port && r.id == a.route.id && r.mask == a.route.mask &&
              b.high_water >= a.high_water && b.high_water <= 32 && b.received > a.received &&
              published(b.first_slot) > before.published(a.first_slot) &&
              b.gaps - a.gaps == restart && b.unknown - a.unknown == restart &&
              b.lost == a.lost && b.overruns == a.overruns;
    }
    for (unsigned i = 0; i < ports.size(); ++i) {
        const auto &a = before.ports[i], &b = ports[i];
        std::printf("P%u baud=%u->%u linkState=%u->%u max_us(response/capture/scheduler)"
                    "=%u/%u/%u->%u/%u/%u", i + 1, a.baud, b.baud, a.state, b.state,
                    a.max_response, a.max_capture, a.max_scheduler,
                    b.max_response, b.max_capture, b.max_scheduler);
        counter("wireJobs", a.jobs, b.jobs, ok);
        std::printf("\n  errors");
        static constexpr const char *names[] = {"uart", "crc", "timeout", "baudSwitch",
                                                "rxDMA", "txDMA", "captureTimeout"};
        for (unsigned j = 0; j < b.errors.size(); ++j)
            counter(names[j], a.errors[j], b.errors[j], ok);
        std::printf("\n");
        ok &= a.errors == b.errors;
    }
    return ok;
}

} // namespace test
