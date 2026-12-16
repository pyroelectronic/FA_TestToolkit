// Offline regression for a pending restart observed on the real P1 MAG route.
#include "records.hpp"
#include "sdo.hpp"
#include <cassert>
#include <cstdio>

namespace {
enum class Case { normal, announced, unconfirmed, late, fault, stalled, missing, wrong_session };

bool replay(Case scenario) {
    test::Records records(1, {{1, 2, 1}});
    alignas(8) uint8_t bytes[256]{};
    const uint8_t *data[] = {bytes};
    int64_t now = 1;
    auto emit = [&](uint32_t quality, unsigned seq) {
        EC_WRITE_U32(bytes, quality);
        EC_WRITE_U32(bytes + 4, seq);
        EC_WRITE_U32(bytes + 8, 13);
        EC_WRITE_U32(bytes + 12, 1);
        bytes[54] = 1;
        bytes[55] = 2;
        bytes[57] = 1;
        records.consume(data, now, now);
    };
    if (scenario == Case::announced || scenario == Case::unconfirmed) emit(0x8cf, 172);
    else emit(scenario == Case::fault ? 0x40f : 0x00f, 172);

    for (unsigned block = 0; block < 6; ++block) {
        now += 320'000'000;
        if (block && scenario == Case::stalled) {
            emit(0x00f, 173);
            continue;
        }
        const bool start = !block && scenario != Case::unconfirmed;
        EC_WRITE_U32(bytes + 16, 3513135628u);
        EC_WRITE_U32(bytes + 20, block);
        const uint64_t first = block * 32 + (scenario == Case::missing && block > 2);
        EC_WRITE_U64(bytes + 24, first);
        EC_WRITE_U32(bytes + 40, start ? 4 : 0);
        EC_WRITE_U32(bytes + 44, start ? UINT32_MAX : 0);
        EC_WRITE_U16(bytes + 48, 32);
        EC_WRITE_U16(bytes + 50, 6);
        EC_WRITE_U16(bytes + 52, 192);
        EC_WRITE_U16(bytes + 58, 3);
        EC_WRITE_U16(bytes + 62, 32);
        EC_WRITE_S16(bytes + 64, -32768);
        emit(start ? 0x8df : 0x01f, 173 + block);
        for (auto &v : bytes) v = 0;
        if (!block && scenario == Case::late) emit(0x8cf, 173);
    }
    records.expect(0, 13, 1, 32, 6, scenario == Case::wrong_session ? 1 : 3513135628u, 100000);
    return records.report(false);
}
} // namespace

int main() {
    assert(replay(Case::normal));
    assert(replay(Case::announced));
    for (auto c : {Case::unconfirmed, Case::late, Case::fault, Case::stalled,
                   Case::missing, Case::wrong_session}) assert(!replay(c));
    std::puts("Eight MAG decoder regression cases OK");
}
