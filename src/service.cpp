#include "service.hpp"
#include "sdo.hpp"

#include <algorithm>
#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <thread>
#include <utility>

namespace test {
namespace {
using namespace std::chrono_literals;
using Bytes = std::vector<uint8_t>;
constexpr uint8_t capabilities = 0x03, bind = 0x30, release = 0x31,
                  start_stream = 0x32, stop_stream = 0x33, read_status = 0x34;
constexpr unsigned chunk_size = 96;

uint16_t control(uint8_t port) {
    if (port != 1 && port != 2) throw std::invalid_argument("expected sensor port 1 or 2");
    return port == 1 ? 0xb000 : 0xb010;
}

uint32_t next_id(uint32_t last) { return last == UINT32_MAX ? 1 : last + 1; }

const char *result_name(uint16_t code) {
    static constexpr const char *names[]{
        "OK", "QUEUED", "IN_PROGRESS", "INVALID_REQUEST", "OFFLINE", "SENSOR_CHANGED",
        "DATA_CHANGED", "UNSUPPORTED", "QUEUE_TIMEOUT", "WIRE_TIMEOUT", "UART_ERROR",
        "FRAME_CRC_ERROR", "SENSOR_REJECTED", "OUTCOME_UNKNOWN", "CANCELLED_BEFORE_TX",
        "INVALID_STATE", "RESTORE_FAILED", "OBSERVATION_TIMEOUT", "RESOURCE_LIMIT",
        "ROUTE_CONFLICT", "STREAM_NOT_ROUTED", "PDO_NOT_ASSIGNED", "UNSUPPORTED_SYNC_MODE",
        "LINK_SWITCH_FAILED", "STREAM_STATE_UNKNOWN"
    };
    return code < std::size(names) ? names[code] : "UNKNOWN_RESULT";
}

// FS_Admission may identify another source on the same port as the limiting one.
void admission(const Bytes &data) {
    static constexpr const char *reasons[]{
        "unknown", "PDI proof", "publication fault", "PDI budget", "missing SM2 cycle",
        "cycle tolerance", "source status", "buffer capacity", "PDO rate", "wire cost",
        "port load", "revisit vs buffer duration"
    };
    if (data.size() != 48 || std::memcmp(data.data(), "FAAD\1", 5)) {
        std::printf("  FAADv1 unavailable (%zu bytes)\n", data.size());
        return;
    }
    const auto *p = data.data();
    const auto flags = EC_READ_U32(p + 8);
    std::printf("  FAADv1 P%u id=%u reason=%u (%s) flags=0x%08x PDI_failures=0x%04x"
                " policy_us=%u observed_us=%u PDI_us=%u maxTaskGap_us=%u baud=%u"
                " capacity_blocks=%u rate_mHz=%u value=%u limit=%u\n",
                p[6], p[7], p[5], p[5] < std::size(reasons) ? reasons[p[5]] : "unknown",
                flags, flags >> 16, EC_READ_U32(p + 12), EC_READ_U32(p + 16),
                EC_READ_U32(p + 20), EC_READ_U32(p + 24), EC_READ_U32(p + 28),
                EC_READ_U32(p + 32), EC_READ_U32(p + 36), EC_READ_U32(p + 40),
                EC_READ_U32(p + 44));
}

struct Reply {
    uint32_t generation, total;
    Bytes data;
};

// fa_sensor_service.c:Envelope/Submit. The slave retains its last ID across ACK
// and EtherCAT state changes. Never clear a foreign result or replay a mutation.
Reply request(Sdo &sdo, const Source &src, uint8_t op, uint32_t generation = 0,
              uint8_t slot = 0, uint32_t offset = 0, uint16_t length = 0) {
    const uint16_t ctl = control(src.port), resp = ctl + 1;
    auto state = sdo.u8(resp, 1);
    const auto previous = sdo.u32(resp, 2);
    if (state) {
        std::fprintf(stderr, "0x%04x already occupied state=%u accepted=%u completed=%u"
                     " op=0x%02x result=0x%04x\n", resp, state, previous,
                     sdo.u32(resp, 3), sdo.u8(resp, 4), sdo.u16(resp, 6));
        throw std::runtime_error("existing service transaction left untouched");
    }
    const uint32_t tx = next_id(previous);
    const uint16_t object = op == capabilities ? 0 : src.id;
    alignas(uint32_t) uint8_t wire[32]{1, op};
    EC_WRITE_U32(wire + 4, tx);
    EC_WRITE_U32(wire + 8, src.sensor_generation);
    EC_WRITE_U32(wire + 12, generation);
    EC_WRITE_U16(wire + 16, object);
    EC_WRITE_U16(wire + 18, length);
    EC_WRITE_U32(wire + 20, offset);
    EC_WRITE_U32(wire + 24, slot);
    sdo.write(ctl, 1, wire, sizeof(wire));

    // The longest permitted firmware deadline is 10 s queue + 3 x 2 s reads
    // + 10 s mutation. Polling is independent of the cyclic PDO worker.
    const auto deadline = std::chrono::steady_clock::now() + 30s;
    while ((state = sdo.u8(resp, 1)) == 1 || state == 2) {
        if (std::chrono::steady_clock::now() >= deadline)
            throw std::runtime_error("service timeout, outcome unknown, no retry");
        std::this_thread::sleep_for(5ms);
    }
    const auto accepted = sdo.u32(resp, 2), completed = sdo.u32(resp, 3);
    if (state < 3 || state > 5 || accepted != tx || completed != tx ||
        sdo.u8(resp, 4) != op || sdo.u16(resp, 5) != object) {
        std::fprintf(stderr, "0x%04x op=0x%02x tx=%u state=%u accepted=%u completed=%u\n",
                     resp, op, tx, state, accepted, completed);
        throw std::runtime_error("uncorrelated service reply, no ACK");
    }

    const auto result = sdo.u16(resp, 6);
    const auto command = sdo.u8(resp, 7), sensor_error = sdo.u8(resp, 8);
    const auto sensor = sdo.u32(resp, 9), gen = sdo.u32(resp, 10);
    const auto total = sdo.u32(resp, 11), position = sdo.u32(resp, 12);
    const auto count = sdo.u16(resp, 13);
    std::printf("service P%u op=0x%02x object=%u tx=%u state=%u result=0x%04x(%s)"
                " cmd=0x%02x sensorError=0x%02x sensorGen=%u dataGen=%u offset=%u"
                " bytes=%u/%u elapsed_ms=%u\n", src.port, op, object, tx, state,
                result, result_name(result), command, sensor_error, sensor, gen,
                position, count, total, sdo.u32(resp, 14));
    auto data = sdo.read(resp, 15);
    if (data.size() != chunk_size || count > chunk_size)
        throw std::runtime_error("invalid service response size");
    data.resize(count);
    if (op == start_stream && result == 0x12) admission(data);
    // ResponseData and the admission evidence disappear on ACK.
    sdo.put32(ctl, 3, tx);
    if (result != 0) throw std::runtime_error(result_name(result));
    if (state != 3) throw std::runtime_error("successful result without DONE");
    if (sensor != src.sensor_generation || sensor_error || position != offset ||
        (length && count != length) || (op >= start_stream && op <= stop_stream &&
        (command != op - 1 || count != 1 || total != 1 || data[0] != src.id || gen)))
        throw std::runtime_error("inconsistent service response or sensor ACK");
    return {gen, total, std::move(data)};
}

// A status offset-zero request opens one frozen snapshot. Continuations must
// name that same generation, even if background sensor polling has advanced.
Bytes chunks(Sdo &sdo, const Source &src, uint8_t op, unsigned total) {
    uint32_t generation = op == capabilities ? src.descriptor_generation : 0;
    Bytes data;
    for (unsigned offset = 0; offset < total; offset += chunk_size) {
        auto reply = request(sdo, src, op, generation, 0, offset,
                             uint16_t(std::min(chunk_size, total - offset)));
        if (!reply.generation || (generation && reply.generation != generation) ||
            reply.total != total)
            throw std::runtime_error("service snapshot generation or size changed");
        generation = reply.generation;
        data.insert(data.end(), reply.data.begin(), reply.data.end());
    }
    return data;
}

void change_route(Sdo &sdo, const Source &src, uint8_t slot, bool attach, uint32_t &generation) {
    if (slot >= 8) throw std::invalid_argument("invalid route slot");
    const uint16_t index = 0x8200 + slot;
    uint32_t prior = generation;
    if (attach) {
        if (sdo.u8(index, 3) || !sdo.u8(index, 7))
            throw std::runtime_error("ROUTE needs an unbound assigned slot");
        prior = sdo.u32(index, 4);
    } else {
        // FA_Stream_GetRoute reports routeState 4 after a denied admission.
        // StreamState must still independently confirm STOPPED in both cases.
        const auto state = sdo.u8(index, 3);
        const bool rejected = state == 4 && sdo.u16(0xa100 + slot, 2) == 0x12;
        if (!prior || (state != 1 && !rejected) ||
            sdo.u8(index, 1) != src.port || sdo.u8(index, 2) != src.id ||
            sdo.u32(index, 4) != prior || sdo.u32(index, 5) != src.sensor_generation ||
            sdo.u32(index, 6) != src.descriptor_generation || sdo.u8(index, 9) != 0)
            throw std::runtime_error("cannot confirm stopped route ownership before UNROUTE");
    }
    auto reply = request(sdo, src, attach ? bind : release,
                         attach ? src.descriptor_generation : prior, slot);
    const auto *p = reply.data.data();
    const uint8_t port = attach ? src.port : 0, id = attach ? src.id : 0xff;
    // FS_RouteResult keeps the last sensor and descriptor generations on release.
    if (reply.total != 20 || reply.data.size() != 20 || p[0] != 1 || p[1] != slot ||
        p[2] != port || p[3] != id || EC_READ_U32(p + 4) != reply.generation ||
        reply.generation != next_id(prior) || EC_READ_U32(p + 8) != src.sensor_generation ||
        EC_READ_U32(p + 12) != src.descriptor_generation || EC_READ_U32(p + 16) != attach)
        throw std::runtime_error("inconsistent ROUTE/UNROUTE response");
    // Keep ownership evidence even if one of the following uploads fails.
    // UNROUTE independently checks the stopped source and this exact generation.
    generation = reply.generation;
    if (sdo.u8(index, 1) != port || sdo.u8(index, 2) != id || sdo.u8(index, 3) != attach ||
        sdo.u32(index, 4) != reply.generation || sdo.u32(index, 5) != src.sensor_generation ||
        sdo.u32(index, 6) != src.descriptor_generation || sdo.u8(index, 7) != 1 ||
        bool(sdo.u8(index, 8) & (1u << slot)) != attach || sdo.u8(index, 9) != 0)
        throw std::runtime_error("online route readback disagrees with service result");
    std::printf("%s P%u id=%u slot=%u routeGen=%u verified\n",
                attach ? "ROUTE" : "UNROUTE", src.port, src.id, slot, reply.generation);
}
} // namespace

Source Service::describe(uint8_t port, uint8_t id) {
    const uint16_t ctl = control(port), info = ctl - 0x2000, session = info + 1;
    if (sdo.u16(ctl, 4) != 0x100 || sdo.u16(ctl, 5) != chunk_size || !(sdo.u32(ctl, 6) & 1))
        throw std::runtime_error("unsupported EC100 service interface");
    Source source{port, id};
    source.sensor_generation = sdo.u32(session, 1);
    source.descriptor_generation = sdo.u32(session, 2);
    const auto streams = sdo.u8(info, 16);
    const auto raw_length = sdo.u16(session, 3);
    if (!source.sensor_generation || !source.descriptor_generation || !streams ||
        !sdo.u8(info, 2) || !sdo.u8(info, 3) || !sdo.u8(info, 4) || !(sdo.u32(info, 13) & 2) ||
        sdo.u8(session, 4) != 1 || !sdo.u8(session, 5) || !sdo.u8(session, 6) ||
        raw_length > 1024 || 4u + 28u * (sdo.u8(info, 15) + streams) > raw_length)
        throw std::runtime_error("sensor offline or no usable V1 raw stream descriptors");

    // GET_STREAM_CAPABILITIES returns exactly the original 28-byte entries.
    const auto entries = chunks(sdo, source, capabilities, 28u * streams);
    bool found = false;
    for (unsigned i = 0; i < streams; ++i) {
        const auto *p = entries.data() + 28 * i;
        const auto rate = EC_READ_U32(p + 4);
        const auto block = EC_READ_U16(p + 8), bytes = EC_READ_U16(p + 10);
        std::printf("descriptor P%u id=%u %.16s type=%u format=%u channels=%u"
                    " Hz=%u samples/block=%u B/sample=%u\n", port, p[0],
                    reinterpret_cast<const char *>(p + 12), p[1], p[2], p[3], rate, block, bytes);
        if (p[0] != id) continue;
        if (found || !p[1] || !rate || !block || bytes != 2 * p[3] ||
            !((p[2] == 1 && p[3] == 3) || (p[2] == 2 && p[3] == 1)) ||
            47u + unsigned(block) * bytes > 1024u)
            throw std::runtime_error("ambiguous or unsupported stream descriptor");
        if (id == 2 && (p[1] != 3 || p[2] != 1 || rate != 100 || block != 32))
            throw std::runtime_error("stream 2 does not match the MAG reference profile");
        source.type = p[1];
        source.format = p[2];
        source.channels = p[3];
        source.rate_hz = rate;
        source.block_samples = block;
        source.bytes_per_sample = bytes;
        found = true;
    }
    if (!found) throw std::runtime_error("requested stream missing from descriptor");
    return source;
}

void Service::route(const Source &src, uint8_t slot, uint32_t &generation) {
    change_route(sdo, src, slot, true, generation);
}

void Service::unroute(const Source &src, uint8_t slot, uint32_t generation) {
    change_route(sdo, src, slot, false, generation);
}

void Service::start(const Source &src) { request(sdo, src, start_stream); }
void Service::stop(const Source &src) { request(sdo, src, stop_stream); }

StreamStatus Service::status(const Source &src) {
    const auto data = chunks(sdo, src, read_status, 136);
    const auto *p = data.data();
    StreamStatus status{p[1] != 0, EC_READ_U32(p + 88), EC_READ_U32(p + 96),
                        EC_READ_U32(p + 100), EC_READ_U32(p + 4), EC_READ_U32(p + 8),
                        EC_READ_U32(p + 12)};
    std::printf("STATUS P%u id=%u active=%u session=%u rate_mHz=%u period_ns=%u"
                " blocks=%u/%u overruns=%u nextRead/Write=%u/%u nextSample=%" PRIu64
                " flags=0x%x timeState=%u discontinuities=%u\n", src.port, p[0], p[1],
                status.session, status.rate_mhz, status.period_ns, status.available,
                status.capacity, status.overruns, EC_READ_U32(p + 16), EC_READ_U32(p + 20),
                EC_READ_U64(p + 24), EC_READ_U32(p + 32), p[93], EC_READ_U32(p + 112));
    if (p[0] != src.id || p[1] > 1 || EC_READ_U16(p + 2) != src.block_samples ||
        !status.capacity || status.available > status.capacity)
        throw std::runtime_error("invalid READ_STREAM_STATUS snapshot");
    return status;
}
} // namespace test
