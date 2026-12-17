#include "stream_test.hpp"
#include "profile.hpp"

#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>

namespace test {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

void StreamTest::control(const std::atomic<bool> &stop) {
    Service service(sdo);
    const auto &routes = plan.routes;
    const auto check_bus = [&] {
        if (broken || stop) throw std::runtime_error("interrupted before acquisition");
    };
    bool baseline = false;
    try {
        // A cold eight-slot configuration needed 694 scheduler periods to
        // reach OP on the AI7020, then 50 good exchanges to arm the test.
        // Leave headroom for the IgH configuration FSM at slow cycle rates.
        auto limit = Clock::now() + 15s;
        if (plan.slots > 4)
            limit += std::chrono::microseconds(750ULL * plan.cycle_us);
        while (!ready) {
            check_bus();
            if (Clock::now() >= limit) throw std::runtime_error("OP/complete WKC timeout");
            std::this_thread::sleep_for(10ms);
        }
        verify_assignment(sdo, plan.slots);
        qualify(sdo, plan.cycle_us, true);
        for (unsigned i = 0; i < routes.size(); ++i) {
            check_bus();
            const auto &r = routes[i];
            auto &src = jobs[i].src;
            src = service.describe(r.port, r.id);
            for (unsigned slot = 0; slot < plan.slots; ++slot) {
                if (!(r.mask & (1u << slot))) continue;
                check_bus();
                service.route(src, slot, generation[slot]);
            }
            if (service.status(src).active)
                throw std::runtime_error("source already active before START");
        }
        before.capture(sdo, plan.slots, routes);
        baseline = true;
        for (unsigned i = 0; i < routes.size(); ++i) {
            auto &job = jobs[i];
            qualify(sdo, plan.cycle_us, false);
            check_bus();
            // The firmware performs the atomic SM2/transport/buffer admission.
            job.attempted = true;
            service.start(job.src);
            job.started = true;
            job.status = service.status(job.src);
            if (!job.status.active || (job.src.id == 2 && job.status.rate_mhz != 100000))
                throw std::runtime_error("active STATUS does not match requested profile");
        }
        std::printf("acquisition slots=%u sources=%zu seconds=%u\n",
                    plan.slots, routes.size(), plan.seconds);
        const auto end = Clock::now() + std::chrono::seconds(plan.seconds);
        acquiring = true;
        while (!stop && !broken && (!plan.seconds || Clock::now() < end))
            std::this_thread::sleep_for(10ms);
        acquiring = false;
        complete = before.live(sdo) && !broken;
        qualify(sdo, plan.cycle_us, false);
    } catch (const std::exception &e) {
        complete = false;
        std::fprintf(stderr, "stream control: %s\n", e.what());
        if (baseline && !broken) {
            try { before.live(sdo); }
            catch (const std::exception &why) { std::fprintf(stderr, "diagnosis: %s\n", why.what()); }
        }
    }

    // Stop only this run's sources. An ambiguous START needs an independent
    // status check. Never resubmit START, STOP or a transaction with an unclear ACK.
    bool settled = true;
    for (unsigned i = routes.size(); i-- > 0;) {
        auto &job = jobs[i];
        if (!job.attempted) continue;
        try {
            if (!job.started) job.started = service.status(job.src).active;
            if (job.started) {
                service.stop(job.src);
                const auto status = service.status(job.src);
                if (status.active) throw std::runtime_error("source still active after STOP");
                if (status.overruns != job.status.overruns) complete = false;
            }
            job.stopped = true;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "P%u/%u unresolved STOP: %s, no retry\n",
                         job.src.port, job.src.id, e.what());
            complete = settled = false;
        }
    }
    if (baseline && settled) {
        try {
            after.capture(sdo, plan.slots, routes);
            snapshots = true;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "post-STOP diagnosis: %s\n", e.what());
            complete = false;
        }
    }
    for (unsigned i = routes.size(); i-- > 0;) {
        const auto &job = jobs[i];
        if (job.attempted && !job.stopped) continue;
        for (unsigned slot = 0; slot < plan.slots; ++slot) {
            if (!(routes[i].mask & (1u << slot)) || !generation[slot]) continue;
            try { service.unroute(job.src, slot, generation[slot]); }
            catch (const std::exception &e) {
                std::fprintf(stderr, "UNROUTE slot %u: %s\n", slot, e.what());
                complete = false;
            }
        }
    }
    done = true;
}

bool StreamTest::report() {
    for (unsigned i = 0; i < plan.routes.size(); ++i) {
        const auto &job = jobs[i];
        if (!job.started) continue;
        for (unsigned slot = 0; slot < plan.slots; ++slot) {
            if (!(plan.routes[i].mask & (1u << slot))) continue;
            records.expect(slot, generation[slot], job.src.sensor_generation,
                           job.src.block_samples, job.src.bytes_per_sample, job.status.session,
                           job.status.rate_mhz ? job.status.rate_mhz : job.src.rate_hz * 1000);
        }
    }
    bool ok = records.report(plan.verbose);
    if (snapshots) {
        ok &= after.report(before, records.restart_slots());
        for (unsigned i = 0; i < plan.slots; ++i) {
            const auto a = before.published(i), b = after.published(i);
            if (b < a || b - a != records.received(i)) {
                std::fprintf(stderr, "slot %u published %u->%u received %u\n",
                             i, a, b, records.received(i));
                ok = false;
            }
        }
    }
    return complete && snapshots && ok;
}
} // namespace test
