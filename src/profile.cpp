#include "profile.hpp"
#include "ec100.hpp"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>

namespace test {
namespace {
using namespace std::chrono_literals;

void require(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}

void preop(Sdo &s, unsigned required = 1) {
    ec_slave_info_t slave{};
    unsigned stable = 0;
    for (unsigned i = 0; i < 200; ++i) {
        if (!ecrt_master_get_slave(s.master, s.position, &slave) &&
            slave.al_state == EC_AL_STATE_PREOP && !slave.error_flag &&
            slave.vendor_id == ec100::vendor_id && slave.product_code == ec100::product_code &&
            slave.revision_number == ec100::revision) {
            if (++stable == required) return;
        } else stable = 0;
        std::this_thread::sleep_for(20ms);
    }
    throw std::runtime_error("EC100 not in PREOP, cannot change assignment");
}

void free_pool(Sdo &s) {
    for (unsigned p : {0u, 16u}) {
        const auto active = s.u32(0xa002 + p, 6), unknown = s.u32(0xa002 + p, 7);
        const auto service = s.u8(0xb001 + p, 1);
        if (active || unknown || service) {
            std::fprintf(stderr, "P%u active=%x unknown=%x service=%u\n",
                         1 + p / 16, active, unknown, service);
            throw std::runtime_error("stream or service still owned, inspect before changing profile");
        }
    }
    for (unsigned i = 0; i < 8; ++i) {
        if (const auto state = s.u8(0x8200 + i, 3)) {
            std::fprintf(stderr, "slot %u route state=%u\n", i, state);
            throw std::runtime_error("existing route, leaving assignment alone");
        }
    }
}

uint16_t tx_index(unsigned p) {
    return p < 4 ? ec100::tx[p].index : 0x1a20 + p - 4;
}

unsigned assignment(Sdo &s) {
    require(s.u8(0x1c12, 0) == 1 && s.u16(0x1c12, 1) == 0x1601, "unexpected SM2");
    const unsigned n = s.u8(0x1c13, 0);
    require(n >= 4 && n <= 12, "invalid SM3 assignment count");
    uint16_t entries[12]{};
    for (unsigned p = 0; p < n; ++p) {
        entries[p] = s.u16(0x1c13, p + 1);
        if (entries[p] != tx_index(p)) {
            std::fprintf(stderr, "CoE 1c13:%02x = %04x expected %04x\n",
                         p + 1, entries[p], tx_index(p));
            throw std::runtime_error("unexpected SM3 assignment or order");
        }
    }
    std::printf("CoE 1c13[%u]", n);
    for (unsigned p = 0; p < n; ++p) std::printf(" %04x", entries[p]);
    std::puts("");
    return n - 4;
}

void assign(Sdo &s, unsigned slots) {
    preop(s);
    s.put8(0x1c13, 0, 0);
    for (unsigned p = 0; p < 4 + slots; ++p) s.put16(0x1c13, p + 1, tx_index(p));
    s.put8(0x1c13, 0, 4 + slots);
    verify_assignment(s, slots);
}

void check_entry(Sdo &s, uint16_t pdo, unsigned n, ec100::Entry e) {
    const uint32_t expected = uint32_t(e.index) << 16 | unsigned(e.subindex) << 8 | e.bits;
    const auto actual = s.u32(pdo, n);
    if (expected != actual) {
        std::fprintf(stderr, "CoE %04x:%02x=%08x expected=%08x\n", pdo, n, actual, expected);
        throw std::runtime_error("fixed mapping differs from reference");
    }
}
} // namespace

void verify_assignment(Sdo &s, unsigned slots) {
    require(assignment(s) == slots, "online assignment differs from requested profile");
}

void Profile::setup(Sdo &s, unsigned slots, unsigned cycle_us) {
    preop(s);
    require(s.u8(0xf901, 0) == 12 && s.u16(0xf901, 1) == 0x100 && s.u8(0xf901, 2) == 8 &&
            s.u16(0xf901, 3) == 256 && s.u16(0xf901, 4) == 64 && s.u16(0xf901, 5) == 192 &&
            s.u8(0xf901, 6) == 4 && s.u16(0xf901, 7) == 2260 && s.u32(0xf901, 9) == 2 &&
            s.u16(0xf901, 10) == 1 && s.u16(0xf901, 11) == 0x22 && s.u16(0xf901, 12) == 32,
            "unsupported EC100 stream interface");
    std::puts("F901 v1.0 slots=8 record=64+192 maxTx=2260 queue=32");
    previous_slots = assignment(s);
    free_pool(s);
    output = s.u16(0x1c32, 1);
    input = s.u16(0x1c33, 1);
    measure = s.u16(0x1c33, 8);
    cycle = s.u32(0x820f, 1);
    guard = s.u32(0x820f, 2);
    std::printf("PREOP sync=%04x/%04x policy=%u guard=%u measure=%u\n",
                output, input, cycle, guard, measure);
    require(measure <= 1, "unexpected measurement control");
    changed = true;
    if (output != 1) s.put16(0x1c32, 1, 1);
    if (input != 0x22) s.put16(0x1c33, 1, 0x22);
    if (cycle != cycle_us) s.put32(0x820f, 1, cycle_us);
    if (guard != 500) s.put32(0x820f, 2, 500);
    if (previous_slots != slots) assign(s, slots);
}

void Profile::restore(Sdo &s) {
    if (!changed) return;
    // On immediate deactivation the previous PREOP can still be cached.
    // Wait for the IDLE FSM to settle before the first mailbox operation.
    preop(s, 26);
    free_pool(s);
    if (s.u8(0x1c13, 0) != 4 + previous_slots) assign(s, previous_slots);
    else verify_assignment(s, previous_slots);
    if (s.u16(0x1c33, 8) != measure) s.put16(0x1c33, 8, measure);
    if (s.u16(0x1c32, 1) != output) s.put16(0x1c32, 1, output);
    if (s.u16(0x1c33, 1) != input) s.put16(0x1c33, 1, input);
    if (s.u32(0x820f, 1) != cycle) s.put32(0x820f, 1, cycle);
    if (s.u32(0x820f, 2) != guard) s.put32(0x820f, 2, guard);
    require(s.u16(0x1c33, 8) == measure && s.u16(0x1c32, 1) == output &&
            s.u16(0x1c33, 1) == input && s.u32(0x820f, 1) == cycle &&
            s.u32(0x820f, 2) == guard, "profile restore verification failed");
    changed = false;
    std::puts("PREOP assignment, sync and policy restored");
}

unsigned register_tx(Sdo &s, ec_slave_config_t *sc, ec_domain_t *domain, unsigned slots,
                     unsigned *offsets) {
    verify_assignment(s, slots);
    require(s.u8(0x1601, 0) == 1, "unexpected 1601 count");
    check_entry(s, 0x1601, 1, ec100::trigger[0]);
    constexpr uint8_t widths[] = {32,32,32,32,32,32,64,64,32,32,16,16,16,8,8,8,8,
                                  16,16,16,192,192,192,192,192,192,192,192};
    ec_pdo_info_t tx[12]{};
    ec_pdo_entry_info_t entries[12][28]{};
    for (unsigned p = 0; p < 4 + slots; ++p) {
        auto &pdo = tx[p];
        pdo.index = tx_index(p);
        pdo.entries = entries[p];
        pdo.n_entries = s.u8(pdo.index, 0);
        require(pdo.n_entries == (p < 4 ? ec100::tx[p].count : std::size(widths)),
                "wrong PDO entry count");
        for (unsigned j = 0; j < pdo.n_entries; ++j) {
            const auto e = p < 4 ? ec100::tx[p].entries[j] :
                ec100::Entry{uint16_t(0x6100 + p - 4), uint8_t(j + 1), widths[j]};
            check_entry(s, pdo.index, j + 1, e);
            entries[p][j] = {e.index, e.subindex, e.bits};
        }
    }
    // Describe the verified PDOs to IgH locally. The EC100 advertises Assign
    // but no PDO Configuration. No SDO writes to the fixed 1Axx objects.
    const ec_sync_info_t sm3{3, EC_DIR_INPUT, 4 + slots, tx, EC_WD_DEFAULT};
    require(!ecrt_slave_config_pdos(sc, 1, &sm3), "IgH SM3 configuration failed");
    unsigned bits = 0;
    for (unsigned p = 0; p < 4 + slots; ++p) {
        const unsigned start = bits;
        for (unsigned j = 0; j < tx[p].n_entries; ++j) {
            unsigned bit{};
            int off = ecrt_slave_config_reg_pdo_entry_pos(sc, 3, p, j, domain, &bit);
            require(off >= 0 && unsigned(off) == 4 + bits / 8 && bit == bits % 8,
                    "SM3 entry registration or offset mismatch");
            if (!j) offsets[p] = off;
            bits += entries[p][j].bit_length;
        }
        std::printf("SM3 0x%04x size=%u B offset=%u\n", tx[p].index, (bits - start) / 8, offsets[p]);
    }
    return bits;
}

void qualify(Sdo &s, unsigned cycle_us, bool measure) {
    if (measure) {
        // SI08 resets SSC maxima. Trigger only after the actual domain is in OP.
        s.put16(0x1c33, 8, 1);
        std::this_thread::sleep_for(350ms);
    }
    const auto out = s.u16(0x1c32, 1), in = s.u16(0x1c33, 1);
    const auto cycle = s.u32(0x820f, 1), guard = s.u32(0x820f, 2);
    const auto enabled = s.u16(0x1c33, 8);
    const auto observed = s.u32(0x1c33, 2), copy = s.u32(0x1c33, 6);
    const auto output_copy = s.u32(0x1c32, 6);
    const auto task_last = s.u32(0xf100, 7), task_max = s.u32(0xf100, 8);
    const auto minimum = s.u32(0x1c33, 5);
    const auto err = s.u8(0x1c33, 0x20) | s.u8(0x1c32, 0x20);
    const auto missed = s.u16(0x1c32, 0x0b), short_cycles = s.u16(0x1c33, 0x0c);
    std::printf("SM sync=%04x/%04x policy=%u us guard=%u us measure=%u SSCmin=%u ns "
                "PDI=%u ns minCycle=%u ns syncError=%u missedSM=%u tooShort=%u\n",
                out, in, cycle, guard, enabled, observed, copy, minimum, err, missed, short_cycles);
    std::printf("  SM2 copy=%u ns F100 task interval last/max=%u/%u us (lifetime max)\n",
                output_copy, task_last, task_max);
    require(out == 1 && in == 0x22 && cycle == cycle_us && guard == 500 && enabled == 1 &&
            !err && !missed && !short_cycles && observed && copy && (copy + 999ULL) / 1000 < cycle &&
            minimum < cycle * 1000ULL,
            "SM sync or current PDI budget invalid");
}
} // namespace test
