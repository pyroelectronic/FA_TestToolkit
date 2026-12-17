/* Run against the read-only EC100 test mocks and production capture module. */
#define main ec100_transport_regression_main
#include "test_rs485.c"
#undef main

static void control_capture(unsigned int port, uint32_t rate, uint8_t cmd)
{
    const uint8_t tx[8] = {0xA5, cmd, 1, 1, 0, 0, 0, 0};
    const uint8_t ack[8] = {0xA5, (uint8_t)(cmd | 0x80), 1, 1, 0, 0, 0, 0};
    const uint8_t nack[9] = {0xA5, 0x7F, 1, 2, 0, cmd, 9, 0, 0};
    const uint64_t end = (170000000ULL + rate - 1) / rate + 500;
    const uint32_t delay[] = {750, 1500, 3000, 5000};
    uint8_t rx[9];
    FA_RS485_CAPTURE result;

    reset();
    CHECK(FA_RS485_SetBaud(port, rate));
    CHECK(startAt(port, tx, sizeof(tx), rx, sizeof(rx), 0, 2000, true, 500));
    CHECK(ports[port].endUs == end);
    finish(port, ack, sizeof(ack), false);
    CHECK(FA_RS485_Poll(port, end - 1, &result) == FA_RS485_BUSY);
    CHECK(FA_RS485_Poll(port, end, &result) == FA_RS485_READY && result.received == 8);

    CHECK(startAt(port, tx, sizeof(tx), rx, sizeof(rx), 10000, 2000, true, 500));
    finish(port, nack, sizeof(nack), true);
    CHECK(FA_RS485_Poll(port, 10340, &result) == FA_RS485_READY && result.received == 9);

    CHECK(startAt(port, tx, sizeof(tx), rx, sizeof(rx), 20000, 2000, true, 500));
    finish(port, ack, 7, false);
    CHECK(FA_RS485_Poll(port, 20000 + end, &result) == FA_RS485_FRAME_ERROR);

    for (size_t i = 0; i < sizeof(delay) / sizeof(delay[0]); ++i) {
        const uint64_t arrival = delay[i] + (160000000ULL + rate - 1) / rate;
        reset();
        CHECK(FA_RS485_SetBaud(port, rate));
        CHECK(startAt(port, tx, sizeof(tx), rx, sizeof(rx), 0, 2000, true, 500));
        if (arrival > end) {
            CHECK(FA_RS485_Poll(port, end, &result) == FA_RS485_TIMEOUT);
            CHECK(!channel[port].busy);
        } else {
            finish(port, ack, sizeof(ack), false);
            CHECK(FA_RS485_Poll(port, end, &result) == FA_RS485_READY);
        }

        reset();
        CHECK(FA_RS485_SetBaud(port, rate));
        CHECK(startAt(port, tx, sizeof(tx), rx, sizeof(rx), 0, 2000, false, 500));
        finish(port, ack, sizeof(ack), false);
        CHECK(FA_RS485_Poll(port, arrival, &result) == FA_RS485_BUSY);
        CHECK(FA_RS485_Poll(port, 2000000, &result) == FA_RS485_READY);
    }
    printf("Port %u, %u bit/s, CMD %02X, Fastfenster %llu us\n",
           port + 1, rate, cmd, (unsigned long long)end);
}

static void parallel_capture(void)
{
    const uint8_t tx[8] = {0xA5, 0x31, 1, 1, 0, 0, 0, 0};
    const uint8_t nack[9] = {0xA5, 0x7F, 1, 2, 0, 0x31, 9, 0, 0};
    uint8_t rx[2][9];
    FA_RS485_CAPTURE result;

    reset();
    CHECK(FA_RS485_SetBaud(0, 5000000));
    CHECK(FA_RS485_SetBaud(1, 5000000));
    CHECK(startAt(0, tx, sizeof(tx), rx[0], sizeof(rx[0]), 0, 2000, true, 500));
    CHECK(startAt(1, tx, sizeof(tx), rx[1], sizeof(rx[1]), 20, 2000, true, 500));
    CHECK(FA_RS485_Poll(0, 534, &result) == FA_RS485_TIMEOUT);
    CHECK(channel[1].busy);
    finish(1, nack, sizeof(nack), true);
    CHECK(FA_RS485_Poll(1, 535, &result) == FA_RS485_READY && result.received == 9);
}

int main(void)
{
    const uint32_t rates[] = {500000, 1000000, 3000000, 5000000, 8000000};
    ec100_transport_regression_main();
    checks = 0;
    for (unsigned int port = 0; port < 2; ++port) {
        for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i) {
            control_capture(port, rates[i], 0x31);
            control_capture(port, rates[i], 0x32);
        }
    }
    parallel_capture();
    printf("PASS control capture baseline: %u assertions\n", checks);
}
