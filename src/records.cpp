#include "records.hpp"
#include "sdo.hpp"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace test {
namespace {
// EC100 V0.4.0 fa_stream.h, FS_Receive and FA_Stream_GetSlotSnapshot.
constexpr unsigned routed = 1, assigned = 2, online = 4, active = 8, valid = 16,
                   timed = 32, gap = 64, unknown = 128, overrun = 256,
                   transport = 512, resource = 1024, changed = 2048;
constexpr unsigned faults = gap | unknown | overrun | transport | resource | changed;
constexpr unsigned first = 1, last = 2, derived = 4;
// Original block flags, independent of the EC100 quality and fragment bits.
constexpr unsigned sensor_time = 2, restart = 4;

struct Header {
    uint32_t quality, sequence, route, sensor, session, block;
    uint64_t sample, timestamp;
    uint32_t sensor_flags, lost;
    unsigned count, width, length, port, id, domain, version, flags, offset, total;
};

Header decode(const uint8_t *p) {
    return {EC_READ_U32(p), EC_READ_U32(p+4), EC_READ_U32(p+8), EC_READ_U32(p+12),
            EC_READ_U32(p+16), EC_READ_U32(p+20), EC_READ_U64(p+24), EC_READ_U64(p+32),
            EC_READ_U32(p+40), EC_READ_U32(p+44), EC_READ_U16(p+48), EC_READ_U16(p+50),
            EC_READ_U16(p+52), p[54], p[55], p[56], p[57], EC_READ_U16(p+58),
            EC_READ_U16(p+60), EC_READ_U16(p+62)};
}

const char *validate(const Header &h) {
    const unsigned required = routed | assigned | online | active | valid;
    if ((h.quality & required) != required) return "inactive source";
    if ((h.width != 2 && h.width != 6) || !h.count || h.length > 192 ||
        h.length != h.count * h.width || UINT64_MAX - h.sample < h.count)
        return "sample size/counter";
    const bool time_valid = h.quality & timed;
    if (h.domain != unsigned(time_valid) || (!time_valid && h.timestamp) ||
        (time_valid && (!(h.sensor_flags & sensor_time) || h.id == 2 || h.width == 2)))
        return "timestamp"; // The current MAG and PCM sources have no native time.
    const unsigned flags = (h.offset ? 0 : first) | (h.offset + h.count == h.total ? last : 0)
                           | (h.offset && time_valid ? derived : 0);
    if (h.flags != flags || h.offset + h.count > h.total ||
        (!(flags & last) && h.length != 192)) return "fragment size/flags";
    if (bool(h.quality & gap) != (h.lost != 0) ||
        bool(h.quality & unknown) != (h.lost == UINT32_MAX)) return "gap metadata";
    return nullptr;
}
} // namespace

Records::Records(unsigned slots, const std::vector<Route> &routes) : count_(slots) {
    if (slots > 8) throw std::invalid_argument("too many stream slots");
    unsigned used = 0;
    for (const Route &r : routes) {
        if (!r.mask || (r.mask >> slots) || (r.mask & used))
            throw std::invalid_argument("invalid or overlapping stream slot masks");
        used |= r.mask;
        sources_[groups_] = {r.port, r.id, r.mask};
        for (unsigned i = 0; i < slots; ++i)
            if (r.mask & (1u << i)) slots_[i].group = groups_;
        ++groups_;
    }
}

void Records::Slot::fail(const char *reason) {
    if (!errors++) {
        error = reason;
        error_quality = quality;
        error_sequence = sequence;
    }
}

void Records::consume(const uint8_t *const *data, int64_t acquisition_ns, int64_t send_ns) {
    for (unsigned i = 0; i < 3; ++i) intervals_[i] = intervals_[i + 1];
    intervals_[3] = previous_send_ ? send_ns - previous_send_ : 0;
    previous_send_ = send_ns;
    if (acquisition_ns) {
        if (!start_) start_ = acquisition_ns;
        end_ = acquisition_ns;
    }
    unsigned fresh = 0;
    for (unsigned i = 0; i < count_; ++i) {
        auto &s = slots_[i];
        const auto *p = data[i];
        const auto h = decode(p);
        const uint32_t previous = s.sequence;
        s.sequence = h.sequence;
        s.quality = h.quality;
        if (h.quality & resource) {
            if (!s.resource_cycles++)
                std::copy_n(intervals_, 4, s.preceding);
            if (acquisition_ns) ++s.window_faults;
        }
        if (h.version != 1 || !(h.quality & assigned) || (h.quality & ~0xfffu)) {
            s.fail("version/quality");
            continue;
        }
        const bool has_data = h.quality & valid;
        if (!has_data) {
            ++s.empty;
            // FS_MarkGap can run immediately before a mapping ISR. With no
            // selected record GetSlotSnapshot exposes the pending restart
            // flags on an empty slot. Require the matching first record below.
            constexpr auto pending = routed | assigned | online | active | changed | gap | unknown;
            if (h.quality == pending && s.group < groups_ && !sources_[s.group].records)
                ++s.pending_restart;
            else if (h.quality & (timed | faults)) s.fail("empty slot fault");
            if (h.count || h.length || h.flags || h.domain || h.timestamp || h.session ||
                h.block || h.sample || h.sensor_flags || h.lost || h.width || h.offset || h.total)
                s.fail("empty slot metadata");
        }
        // Before ROUTE and after UNROUTE, sequence and generation may be nonzero.
        if (!(h.quality & routed)) {
            if (h.quality != assigned || h.port || h.id != 0xff) s.fail("unrouted slot");
            continue;
        }
        if (s.group == 8) {
            s.fail("unexpected route");
            continue;
        }
        auto &g = sources_[s.group];
        if (h.port != g.port || h.id != g.id || !h.route || !h.sensor ||
            (s.route && (h.route != s.route || h.sensor != s.sensor))) {
            s.fail("port/id/generation");
            continue;
        }
        if (s.route && has_data && s.records && h.sequence == previous) {
            if (std::memcmp(s.last, p, sizeof s.last)) s.fail("changed duplicate");
            else ++s.repeats;
            continue;
        }
        if (s.route && h.sequence != previous + unsigned(has_data))
            s.fail("slot sequence");
        s.route = h.route;
        s.sensor = h.sensor;
        if (!has_data) continue;
        if (const char *why = validate(h)) {
            s.fail(why);
            continue;
        }
        if (std::any_of(p + 64 + h.length, p + 256, [](uint8_t v) { return v != 0; }))
            s.fail("nonzero unused payload");

        // Each epoch consumes one queue in ascending slot order per source.
        const unsigned lower = g.mask & ((1u << i) - 1);
        if (lower & ~fresh) s.fail("striping hole");
        else if (lower && !(lower & (lower - 1))) ++g.striped_cycles;
        fresh |= 1u << i;
        if (!g.records) {
            g.first = h.sample;
            if (h.offset) s.fail("missing first fragment");
        } else {
            const auto prev = decode(slots_[g.last_slot].last);
            if (h.sensor != prev.sensor || h.session != prev.session || h.width != prev.width)
                s.fail("source/session changed");
            else if (h.sample != prev.sample + prev.count) {
                if (h.sample > prev.sample + prev.count)
                    g.missing += h.sample - (prev.sample + prev.count);
                s.fail("sample discontinuity");
            }
            if (prev.flags & last) {
                // A transfer covers 1..4 blocks. Check the inferred size
                // against the online descriptor in expect() after capture.
                const uint32_t blocks = h.block - prev.block;
                if (h.offset || !blocks || blocks > 4 || prev.total % blocks ||
                    (g.inferred_block && g.inferred_block != prev.total / blocks))
                    s.fail("block sequence");
                else g.inferred_block = prev.total / blocks;
            } else if (h.offset != prev.offset + prev.count || h.total != prev.total ||
                       h.block != prev.block || h.sensor_flags != prev.sensor_flags) {
                s.fail("fragment order/metadata");
            }
        }

        // FA_SENSOR_PROTOCOL_V1 section 9.2 marks the first block after START.
        // Keep this boundary visible, separate from losses within the session.
        if (!g.records && !h.offset && (h.sensor_flags & ~sensor_time) == restart &&
            (h.quality & faults) == (changed | gap | unknown)) {
            restarts_ |= g.mask;
        } else {
            if (h.quality & gap) ++g.gaps;
            if (h.quality & unknown) ++g.unknown;
            else g.gap_samples += h.lost;
            if (h.quality & overrun) ++g.overruns;
            if (h.quality & transport) ++g.transport;
            if ((h.quality & faults) || (h.sensor_flags & ~(sensor_time | restart)) ||
                (!h.offset && (h.sensor_flags & restart))) s.fail("stream quality/sensor flags");
        }
        // Format 1 is signed XYZ (including MAG), format 2 signed mono PCM.
        for (unsigned n = 0; n < h.length; n += h.width)
            for (unsigned c = 0; c < h.width / 2; ++c) {
                const int v = EC_READ_S16(p + 64 + n + 2*c);
                g.low[c] = std::min(g.low[c], v);
                g.high[c] = std::max(g.high[c], v);
            }
        if (h.flags & last) ++g.transfers;
        if (h.count != h.total) ++g.fragments;
        g.samples += h.count;
        ++g.records;
        if (acquisition_ns) {
            if (!g.first_arrival) g.first_arrival = acquisition_ns;
            const auto dt = acquisition_ns - (g.last_arrival ? g.last_arrival : start_);
            g.max_interval = std::max(g.max_interval, dt);
            g.last_arrival = acquisition_ns;
            g.timed_samples += h.count;
            ++g.timed_records;
        }
        ++s.records;
        g.last_slot = i;
        std::memcpy(s.last, p, sizeof s.last);
    }
}

void Records::expect(unsigned slot, uint32_t route_generation, uint32_t sensor_generation,
                     unsigned block_samples, unsigned bytes_per_sample, uint32_t session,
                     uint32_t rate_mhz) {
    auto &s = slots_[slot];
    auto &g = sources_[s.group];
    g.rate_mhz = rate_mhz;
    g.block_samples = block_samples;
    if (!s.route || s.route != route_generation || s.sensor != sensor_generation)
        s.fail("ROUTE generation mismatch");
    if (!s.records) return; // A slow source may only ever populate the first slot.
    const auto h = decode(s.last);
    if (h.session != session) s.fail("STATUS session mismatch");
    if (h.width != bytes_per_sample || !block_samples || h.total % block_samples ||
        h.total / block_samples > 4 || (g.inferred_block && g.inferred_block != block_samples))
        s.fail("descriptor mismatch");
}

bool Records::report(bool verbose) const {
    bool ok = true;
    for (unsigned i = 0; i < count_; ++i) {
        const auto &s = slots_[i];
        std::printf("slot=%u records=%u empty=%u repeats=%u errors=%u", i, s.records,
                    s.empty, s.repeats, s.errors);
        if (s.errors || !(s.empty || s.records)) ok = false;
        if (s.error) std::printf(" first_error=%s q=0x%03x seq=%u", s.error,
                                 s.error_quality, s.error_sequence);
        if (s.pending_restart) {
            std::printf(" pendingRestart=%u", s.pending_restart);
            if (!(restarts_ & (1u << i))) ok = false;
        }
        std::printf("\n");
        if (s.resource_cycles)
            std::printf("  resourceCycles=%u inWindow=%u first_send_history_us=%.1f/%.1f/%.1f/%.1f\n",
                        s.resource_cycles, s.window_faults, s.preceding[0] / 1e3,
                        s.preceding[1] / 1e3, s.preceding[2] / 1e3, s.preceding[3] / 1e3);
        if (!s.records) continue;
        const auto h = decode(s.last);
        std::printf("  last P%u/%u v%u q=0x%03x valid=1 seq=%u routeGen=%u sensorGen=%u"
                    " session=%u block=%u first=%" PRIu64 " count=%u width=%u length=%u"
                    " sensorFlags=0x%x flags=0x%x offset=%u total=%u gapBefore=%u"
                    " timeValid=%u domain=%u ns=%" PRIu64 "\n",
                    h.port, h.id, h.version, h.quality, h.sequence, h.route, h.sensor,
                    h.session, h.block, h.sample, h.count, h.width, h.length, h.sensor_flags,
                    h.flags, h.offset, h.total, h.lost, unsigned(bool(h.quality & timed)),
                    h.domain, h.timestamp);
        std::printf("  raw_%s", h.width == 6 ? "XYZ" : "PCM");
        for (unsigned n = 0; n < h.count && (verbose || !n); ++n) {
            const auto *p = s.last + 64 + n * h.width;
            if (h.width == 6)
                std::printf(" (%d,%d,%d)", EC_READ_S16(p), EC_READ_S16(p+2), EC_READ_S16(p+4));
            else std::printf(" %d", EC_READ_S16(p));
        }
        std::printf("\n");
    }
    for (unsigned i = 0; i < groups_; ++i) {
        const auto &g = sources_[i];
        const auto h = decode(slots_[g.last_slot].last);
        std::printf("P%u/%u slots=0x%02x records=%" PRIu64 " samples=%" PRIu64
                    " transfers=%u fragments=%u stripedCycles=%u restart=%u"
                    " gaps=%u unknown=%u gapSamples=%" PRIu64 " counterMissing=%" PRIu64
                    " overruns=%u transport=%u", g.port, g.id, g.mask, g.records, g.samples,
                    g.transfers, g.fragments, g.striped_cycles, unsigned(bool(restarts_ & g.mask)),
                    g.gaps, g.unknown, g.gap_samples, g.missing, g.overruns, g.transport);
        if (g.records) {
            std::printf(" first=%" PRIu64 " next=%" PRIu64 " partialTail=%u raw_min/max=",
                        g.first, h.sample + h.count, unsigned(!(h.flags & last)));
            for (unsigned c = 0; c < h.width / 2; ++c)
                std::printf("%s%d/%d", c ? "," : "", g.low[c], g.high[c]);
        } else ok = false;
        std::printf("\n");
        // Distinguish the simultaneous acquisition window from samples received
        // during START/STATUS and STOP. A single block cannot prove continuity.
        const auto duration = end_ - start_;
        const double expected = duration * 1e-12 * g.rate_mhz;
        const auto silence = std::max(g.max_interval, end_ - (g.last_arrival ? g.last_arrival : start_));
        const bool progress = g.transfers >= 2 && (h.flags & last) &&
            g.timed_records >= 2 && duration > 0 &&
            (expected < 4 * g.block_samples ||
             (g.first_arrival <= start_ + duration / 2 && g.last_arrival > start_ + duration / 2 &&
              silence <= duration / 2));
        std::printf("  window_ms=%.1f records=%" PRIu64 " samples=%" PRIu64
                    " nominal_samples=%.1f max_silence_ms=%.1f progress=%u\n",
                    duration / 1e6, g.timed_records, g.timed_samples, expected, silence / 1e6, progress);
        ok &= progress;
    }
    return ok;
}
} // namespace test
