#include "ec100.hpp"
#include <ecrt.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
using namespace std::chrono_literals;
constexpr std::int64_t second = 1'000'000'000;
std::atomic<bool> stop{false};
static_assert(std::atomic<bool>::is_always_lock_free);
void interrupt(int) { stop.store(true); }

std::int64_t now_ns() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * second + t.tv_nsec;
}

struct Bus {
    ec_master_t *master;
    ec_slave_config_t *slave{};
    ec_domain_t *domain{};
    uint8_t *data{};
    unsigned rx[1]{}, tx[4]{}; // actual domain offsets of the five PDOs
    uint16_t position{};
    unsigned slave_count{};
};

void discover(Bus &b) {
    auto *master = b.master;
    // Reserving the master suspends bus scans until activation.
    ec_master_info_t info{};
    const auto deadline = now_ns() + 10 * second;
    while (!stop && now_ns() < deadline) {
        if (ecrt_master(master, &info)) throw std::runtime_error("master info failed");
        if (info.link_up && !info.scan_busy && info.slave_count) break;
        std::this_thread::sleep_for(100ms);
    }
    if (stop || !info.link_up || info.scan_busy || !info.slave_count) {
        std::fprintf(stderr, "link=%u scan_busy=%u slaves=%u\n",
                     info.link_up, info.scan_busy, info.slave_count);
        throw std::runtime_error("no completed bus scan");
    }
    if (ecrt_master_reserve(master)) throw std::runtime_error("cannot reserve master 0");
    if (ecrt_master(master, &info)) throw std::runtime_error("master info failed");
    b.slave_count = info.slave_count;
    unsigned matches = 0;
    for (unsigned i = 0; i < b.slave_count; ++i) {
        ec_slave_info_t s{};
        if (ecrt_master_get_slave(master, i, &s)) throw std::runtime_error("slave info failed");
        if (s.vendor_id != ec100::vendor_id || s.product_code != ec100::product_code) continue;
        std::printf("master=0 slave=%u %s vendor=%08x product=%08x revision=%08x AL=0x%x\n",
                    i, s.name, s.vendor_id, s.product_code, s.revision_number, s.al_state);
        if (s.revision_number != ec100::revision)
            throw std::runtime_error("unexpected EC100 revision");
        b.position = s.position;
        ++matches;
    }
    if (matches != 1) throw std::runtime_error("expected exactly one EC100 on master 0");
}

// IgH loads the scanned assignments into the online slave configuration.
// Validate the actual entries, including sub-byte fields and trailing padding.
template<std::size_t N>
unsigned register_sm(Bus &b, uint8_t sm, ec_direction_t direction,
                     const ec100::Pdo (&expected)[N], unsigned (&offsets)[N]) {
    ec_sync_info_t sync{};
    if (ecrt_master_get_sync_manager(b.master, b.position, sm, &sync) ||
        sync.dir != direction || sync.n_pdos != N) {
        std::fprintf(stderr, "SM%u direction=%d PDOs=%u expected=%zu\n",
                     sm, sync.dir, sync.n_pdos, N);
        throw std::runtime_error("unexpected sync manager assignment");
    }
    unsigned bits = 0;
    for (unsigned p = 0; p < N; ++p) {
        const auto &ref = expected[p];
        ec_pdo_info_t pdo{};
        if (ecrt_master_get_pdo(b.master, b.position, sm, p, &pdo) ||
            pdo.index != ref.index || pdo.n_entries != ref.count) {
            std::fprintf(stderr, "SM%u PDO[%u]=%04x/%u expected=%04x/%u\n",
                         sm, p, pdo.index, pdo.n_entries, ref.index, ref.count);
            throw std::runtime_error("unexpected PDO");
        }
        const unsigned start = bits;
        for (unsigned i = 0; i < ref.count; ++i) {
            ec_pdo_entry_info_t entry{};
            const auto &e = ref.entries[i];
            if (ecrt_master_get_pdo_entry(b.master, b.position, sm, p, i, &entry) ||
                entry.index != e.index || entry.subindex != e.subindex ||
                entry.bit_length != e.bits) {
                std::fprintf(stderr, "PDO %04x[%u]=%04x:%02x/%u expected=%04x:%02x/%u\n",
                             ref.index, i, entry.index, entry.subindex, entry.bit_length,
                             e.index, e.subindex, e.bits);
                throw std::runtime_error("unexpected PDO entry");
            }
            unsigned bit = 0;
            const int offset = ecrt_slave_config_reg_pdo_entry_pos(
                b.slave, sm, p, i, b.domain, &bit);
            if (offset < 0) throw std::runtime_error("PDO registration failed");
            if (i == 0) offsets[p] = offset;
            if (unsigned(offset) != offsets[0] + bits / 8 || bit != bits % 8)
                throw std::runtime_error("inconsistent domain offset");
            bits += entry.bit_length;
        }
        std::printf("SM%u 0x%04x size=%u B offset=%u\n",
                    sm, ref.index, (bits - start) / 8, offsets[p]);
    }
    return bits;
}

void configure(Bus &b, unsigned cycle_us) {
    discover(b);
    b.slave = ecrt_master_slave_config(b.master, 0, b.position, ec100::vendor_id, ec100::product_code);
    b.domain = ecrt_master_create_domain(b.master);
    if (!b.slave || !b.domain) throw std::runtime_error("slave/domain creation failed");
    // IgH requests OP for the reference clock too. Keep this on the EC100.
    if (ecrt_master_select_reference_clock(b.master, b.slave))
        throw std::runtime_error("cannot select EC100 reference clock");
    const auto outputs = register_sm(b, 2, EC_DIR_OUTPUT, ec100::rx, b.rx);
    const auto inputs = register_sm(b, 3, EC_DIR_INPUT, ec100::tx, b.tx);
    const auto bytes = ecrt_domain_size(b.domain);
    std::printf("SM2=%u B SM3=%u B domain=%zu B trigger=0 CLOCK_MONOTONIC period=%u us\n",
                outputs / 8, inputs / 8, bytes, cycle_us);
    if (outputs != 4 * 8 || inputs != 212 * 8 || bytes != 216 ||
        b.rx[0] != 0 || b.tx[0] != 4)
        throw std::runtime_error("expected contiguous 4 B output + 212 B input");
    if (ecrt_master_set_send_interval(b.master, cycle_us) ||
        ecrt_master_activate(b.master) || !(b.data = ecrt_domain_data(b.domain)))
        throw std::runtime_error("master activation failed");
    EC_WRITE_U32(b.data + b.rx[0], 0);
}

struct Sample {
    uint32_t sequence{}, age{}, mask{}, quality{};
    int32_t value{};
    std::int64_t changed{};
    unsigned long updates{}, stale_cycles{};
    bool seen_fresh{};

    void read(const uint8_t *p, bool local, std::int64_t now) {
        // fa_ethercat.c: FA_SensorSerialize and FA_LocalIOSerialize.
        const auto next = EC_READ_U32(p + (local ? 16 : 8));
        if (changed && next != sequence) ++updates;
        if (!changed || next != sequence) changed = now;
        sequence = next;
        age = EC_READ_U32(p + (local ? 20 : 16));
        mask = EC_READ_U32(p + (local ? 24 : 20));
        quality = local ? 0 : EC_READ_U32(p);
        value = EC_READ_S32(p + (local ? 0 : 24));
        if (fresh(now, local)) seen_fresh = true;
        else if (seen_fresh) ++stale_cycles;
    }

    bool fresh(std::int64_t now, bool local) const {
        return updates && now - changed < 100'000'000 && age < 100 && mask &&
               (local || (quality & 0x180u) == 0x80u);
    }
};

struct Stats {
    ec_master_state_t master{};
    ec_slave_config_state_t slave{};
    ec_domain_state_t domain{};
    unsigned long cycles{}, missed{}, good{}, bad_wc{}, lost_op{}, lost_link{}, count_changes{}, errors{};
    std::int64_t now{}, start{}, min_dt{INT64_MAX}, max_dt{}, sum_dt{}, max_late{};
    bool valid{};
    uint32_t counter{}, current_ua{};
    Sample samples[3]{};
    const char *failed_call{};
    int error_code{};

    bool failed(const char *call, int rc) {
        if (!rc) return false;
        ++errors;
        if (!failed_call) {
            failed_call = call;
            error_code = rc;
        }
        return true;
    }
};

bool exchange(const Bus &b, Stats &s) {
    s.valid = false;
    if (s.failed("receive", ecrt_master_receive(b.master)) ||
        s.failed("process", ecrt_domain_process(b.domain)) ||
        s.failed("domain_state", ecrt_domain_state(b.domain, &s.domain)) ||
        s.failed("master_state", ecrt_master_state(b.master, &s.master)) ||
        s.failed("slave_config_state", ecrt_slave_config_state(b.slave, &s.slave)))
        return false;

    const bool op = s.master.link_up && s.slave.online &&
                    s.slave.operational && s.slave.al_state == EC_AL_STATE_OP;
    const bool complete = s.domain.wc_state == EC_WC_COMPLETE && s.domain.working_counter == 3;
    if (s.good) { // Count communication faults separately from startup.
        if (!complete) ++s.bad_wc;
        if (!op) ++s.lost_op;
        if (!s.master.link_up) ++s.lost_link;
        if (s.master.slaves_responding != b.slave_count) ++s.count_changes;
    }
    if (op && complete) {
        ++s.good;
        s.valid = true;
        s.counter = EC_READ_U32(b.data + b.tx[0]);
        s.current_ua = EC_READ_U32(b.data + b.tx[3] + 12);
        for (unsigned i = 0; i < 3; ++i)
            s.samples[i].read(b.data + b.tx[i + 1], i == 2, s.now);
    }
    // Zero resets the firmware's reference counter. Never emit a trigger pulse.
    EC_WRITE_U32(b.data + b.rx[0], 0);
    return !s.failed("queue", ecrt_domain_queue(b.domain)) &&
           !s.failed("send", ecrt_master_send(b.master));
}

void print(const Stats &s, std::int64_t period, bool final) {
    const char *wc = s.domain.wc_state == EC_WC_COMPLETE ? "complete" :
                     s.domain.wc_state == EC_WC_INCOMPLETE ? "incomplete" : "zero";
    std::printf("%s%.3fs n=%lu link=%u slaves=%u AL=0x%x online=%u OP=%u WKC=%u/3(%s)"
                " valid=%lu badWKC=%lu nonOP=%lu linkDown=%lu countMismatch=%lu errors=%lu\n",
                final ? "TOTAL " : "", (s.now - s.start) / 1e9, s.cycles,
                s.master.link_up, s.master.slaves_responding, s.slave.al_state,
                s.slave.online, s.slave.operational, s.domain.working_counter, wc,
                s.good, s.bad_wc, s.lost_op, s.lost_link, s.count_changes, s.errors);
    if (s.cycles > 1) {
        const auto jitter = std::max(period - s.min_dt, s.max_dt - period);
        std::printf("  dt_us(min/avg/max)=%.1f/%.1f/%.1f jitter_max_us=%.1f"
                    " late_max_us=%.1f missed=%lu\n",
                    s.min_dt / 1e3, s.sum_dt / 1e3 / (s.cycles - 1), s.max_dt / 1e3,
                    jitter / 1e3, s.max_late / 1e3, s.missed);
    }
    if (s.valid) {
        std::printf("  counter=%u", s.counter);
        for (unsigned i = 0; i < 3; ++i) {
            const Sample &v = s.samples[i];
            const bool local = i == 2;
            if (local) std::printf("\n  IO");
            else std::printf(" P%u q=%03x", i + 1, v.quality);
            const bool fresh = v.fresh(s.now, local);
            std::printf(" seq=%u age=%ums mask=%04x stale=%lu %s=",
                        v.sequence, v.age, v.mask, v.stale_cycles, local ? "CH1_uV" : "v0");
            if (fresh && (v.mask & 1)) std::printf("%d", v.value);
            else std::printf("n/a");
            if (local && fresh && (v.mask & 8)) std::printf(" I_uA=%u", s.current_ua);
            if (!fresh) std::printf("[unconfirmed]");
            if (final) std::printf(" updates=%lu", v.updates);
        }
        std::printf("\n");
    }
    std::fflush(stdout);
}

int run(const Bus &b, unsigned cycle_us, unsigned seconds) {
    const std::int64_t period = cycle_us * 1000LL;
    // One snapshot slot. A slow terminal can skip a report, never a bus cycle.
    Stats slot{};
    std::atomic<bool> pending{false}, done{false};
    std::thread reporter([&] {
        while (!done) {
            if (pending) {
                const Stats copy = slot;
                pending = false;
                print(copy, period, false);
            }
            std::this_thread::sleep_for(20ms);
        }
    });

    Stats s{};
    s.now = s.start = now_ns();
    auto target = s.start + period;
    auto next_report = s.start + second;
    const auto duration = seconds * second;
    int sleep_error = 0;
    while (!stop) {
        const timespec deadline{target / second, target % second};
        sleep_error = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, nullptr);
        if (sleep_error == EINTR) {
            sleep_error = 0;
            continue;
        }
        if (sleep_error || stop) break;
        const auto previous = s.now;
        s.now = now_ns();
        const auto late = s.now - target;
        s.max_late = std::max(s.max_late, late);
        s.missed += late / period;
        target += (1 + late / period) * period; // skip expired slots, no burst
        if (++s.cycles > 1) {
            const auto dt = s.now - previous;
            s.min_dt = std::min(s.min_dt, dt);
            s.max_dt = std::max(s.max_dt, dt);
            s.sum_dt += dt;
        }
        if (!exchange(b, s)) {
            s.valid = false;
            s.master = {};
            s.slave = {};
            s.domain = {};
            break;
        }
        if (duration && s.now - s.start >= duration) break;
        if (s.now >= next_report) {
            if (!pending) {
                slot = s;
                pending = true;
            }
            next_report += (1 + (s.now - next_report) / second) * second;
        }
    }
    done = true;
    // Collect the last LRW before releasing its domain, then let IgH send
    // any pending state-machine datagram without queuing a new LRW.
    if (s.cycles && !s.errors) {
        std::this_thread::sleep_for(std::chrono::microseconds(cycle_us));
        if (!s.failed("final receive", ecrt_master_receive(b.master)))
            s.failed("final send", ecrt_master_send(b.master));
    }
    s.failed("deactivate", ecrt_master_deactivate(b.master));
    reporter.join();
    print(s, period, true);
    if (s.failed_call)
        std::fprintf(stderr, "IgH %s failed (%d): %s\n", s.failed_call, s.error_code,
                     std::strerror(-s.error_code));
    if (sleep_error) std::fprintf(stderr, "clock_nanosleep: %s\n", std::strerror(sleep_error));
    if (s.errors || sleep_error) return 1;
    if (!s.valid || s.bad_wc || s.lost_op || s.count_changes) return 2;
    if (!s.samples[2].fresh(s.now, true) || s.samples[2].stale_cycles) return 3;
    return 0;
}

unsigned number(std::string_view text) {
    unsigned n{};
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, n);
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::invalid_argument("expected an unsigned integer");
    return n;
}
} // namespace

int main(int argc, char **argv) try {
    unsigned cycle_us = 5000, seconds = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help") {
            std::puts("fa-testtool [--cycle-us 5000] [--seconds 0]\n"
                      "0 seconds: run until SIGINT/SIGTERM. Trigger is always zero.");
            return 0;
        }
        if (i + 1 == argc) throw std::invalid_argument("missing value, see --help");
        if (arg == "--cycle-us") cycle_us = number(argv[++i]);
        else if (arg == "--seconds") seconds = number(argv[++i]);
        else throw std::invalid_argument("unknown option, see --help");
    }
    if (cycle_us < 1000 || cycle_us > 50000)
        throw std::invalid_argument("cycle must be 1000..50000 us");
    std::signal(SIGINT, interrupt);
    std::signal(SIGTERM, interrupt);
    if (ecrt_version_magic() != ECRT_VERSION_MAGIC)
        throw std::runtime_error("IgH library/header version mismatch");
    std::unique_ptr<ec_master_t, decltype(&ecrt_release_master)> master(
        ecrt_open_master(0), ecrt_release_master);
    if (!master) throw std::runtime_error("cannot open IgH master 0");
    Bus bus{master.get()};
    configure(bus, cycle_us);
    return run(bus, cycle_us, seconds);
} catch (const std::exception &e) {
    std::fprintf(stderr, "fa-testtool: %s\n", e.what());
    return 1;
}
