#include "wireless_config.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

static void make_poll(uint8_t f[WC_FRAGMENT_SIZE])
{
    memset(f, 0, WC_FRAGMENT_SIZE);
    f[0] = WC_MAGIC_POLL;
    f[11] = hitbox_crc8_maxim(f, WC_FRAGMENT_SIZE - 1U);
}

static void make_response_fragment(uint8_t f[WC_FRAGMENT_SIZE], uint8_t tid,
                                   uint8_t index, const uint8_t payload[WC_PAYLOAD_SIZE])
{
    uint8_t data[WC_FRAGMENT_DATA_SIZE];
    memcpy(data, payload + (unsigned)index * WC_FRAGMENT_DATA_SIZE, WC_FRAGMENT_DATA_SIZE);
    wc_fragment_encode(f, WC_MAGIC_RESPONSE, tid, index, data);
}

static void activate(wc_transport_t *c, uint32_t now)
{
    uint8_t f[WC_FRAGMENT_SIZE];
    make_poll(f);
    wc_spi_complete(c, f, now);
    assert(wc_session_active(c));
}

static void send_response(wc_transport_t *c, uint8_t tid, const uint8_t payload[WC_PAYLOAD_SIZE],
                          uint32_t now)
{
    for (unsigned i = 0; i < WC_FRAGMENT_COUNT; ++i) {
        uint8_t f[WC_FRAGMENT_SIZE];
        make_response_fragment(f, tid, (uint8_t)i, payload);
        wc_spi_complete(c, f, now + i);
    }
}

static void test_fragment_roundtrip_and_reassembly(void)
{
    wc_transport_t c;
    wc_init(&c);
    uint8_t req[WC_PAYLOAD_SIZE];
    memset(req, 0, sizeof(req));
    req[0] = WC_CMD_WRITE;
    req[1] = 0x22;
    for (unsigned i = 2; i < WC_PAYLOAD_SIZE; ++i) req[i] = (uint8_t)(i * 3U + 1U);

    assert(!wc_host_submit(&c, req, 10));
    uint8_t out[WC_PAYLOAD_SIZE];
    assert(wc_take_response(&c, out));
    assert(out[0] == (WC_CMD_WRITE | WC_RESPONSE_FLAG));
    assert(out[1] == 0x22 && out[2] == WC_STATUS_REJECTED);

    activate(&c, 100);
    assert(wc_host_submit(&c, req, 101));
    for (unsigned step = 0; step < WC_FRAGMENT_COUNT; ++step) {
        uint8_t mosi[WC_FRAGMENT_SIZE];
        wc_spi_prepare(&c, mosi);
        assert(mosi[0] == WC_MAGIC_REQUEST && mosi[1] == 1 && mosi[2] == step);
        assert(wc_fragment_crc_ok(mosi));
        assert(memcmp(mosi + 3, req + step * WC_FRAGMENT_DATA_SIZE, WC_FRAGMENT_DATA_SIZE) == 0);
        uint8_t poll[WC_FRAGMENT_SIZE];
        make_poll(poll);
        wc_spi_complete(&c, poll, 101 + step);
    }
    uint8_t mosi[WC_FRAGMENT_SIZE];
    wc_spi_prepare(&c, mosi);
    assert(mosi[0] == WC_MAGIC_REQUEST && mosi[1] == 1 && mosi[2] == 0);

    uint8_t resp[WC_PAYLOAD_SIZE];
    memset(resp, 0, sizeof(resp));
    resp[0] = (uint8_t)(WC_CMD_WRITE | WC_RESPONSE_FLAG);
    resp[1] = 0x22;
    resp[2] = WC_STATUS_OK;
    for (unsigned i = 3; i < WC_PAYLOAD_SIZE; ++i) resp[i] = (uint8_t)(0xA0U + i);

    static const uint8_t order[WC_FRAGMENT_COUNT] = {0, 2, 1, 3, 4, 5, 6, 7};
    for (unsigned n = 0; n < WC_FRAGMENT_COUNT; ++n) {
        uint8_t f[WC_FRAGMENT_SIZE];
        make_response_fragment(f, 1, order[n], resp);
        wc_spi_complete(&c, f, 110 + n);
        if (n < WC_FRAGMENT_COUNT - 1U) {
            assert(!wc_take_response(&c, out));
        }
    }
    assert(wc_take_response(&c, out));
    assert(memcmp(out, resp, WC_PAYLOAD_SIZE) == 0);
    assert(!wc_take_response(&c, out));

    wc_spi_prepare(&c, mosi);
    for (unsigned i = 0; i < WC_FRAGMENT_SIZE; ++i) assert(mosi[i] == 0);
}

static void test_reject_commands_and_busy(void)
{
    static const uint8_t rejected[] = {0, 5, 6, 7, 9, 0x81, 0xFF};
    wc_transport_t c;
    wc_init(&c);
    activate(&c, 0);
    for (unsigned i = 0; i < sizeof(rejected); ++i) {
        uint8_t req[WC_PAYLOAD_SIZE] = {0};
        req[0] = rejected[i];
        req[1] = (uint8_t)(0x40U + i);
        assert(!wc_host_submit(&c, req, i + 1U));
        uint8_t out[WC_PAYLOAD_SIZE];
        assert(wc_take_response(&c, out));
        assert(out[0] == (uint8_t)(rejected[i] | WC_RESPONSE_FLAG));
        assert(out[1] == req[1] && out[2] == WC_STATUS_REJECTED);
        uint8_t mosi[WC_FRAGMENT_SIZE];
        wc_spi_prepare(&c, mosi);
        for (unsigned j = 0; j < WC_FRAGMENT_SIZE; ++j) assert(mosi[j] == 0);
    }

    static const uint8_t allowed[] = {WC_CMD_INFO, WC_CMD_READ, WC_CMD_WRITE,
                                     WC_CMD_BUTTON, WC_CMD_TELEMETRY};
    for (unsigned i = 0; i < sizeof(allowed); ++i) {
        uint8_t req[WC_PAYLOAD_SIZE] = {0};
        req[0] = allowed[i];
        req[1] = (uint8_t)(0x10U + i);
        assert(wc_cmd_allowed(allowed[i]));
        assert(wc_host_submit(&c, req, 100 + i));
        uint8_t busy[WC_PAYLOAD_SIZE] = {0};
        busy[0] = WC_CMD_READ;
        busy[1] = 0x77;
        assert(!wc_host_submit(&c, busy, 150 + i));
        uint8_t out[WC_PAYLOAD_SIZE];
        assert(wc_take_response(&c, out));
        assert(out[0] == (WC_CMD_READ | WC_RESPONSE_FLAG) && out[1] == 0x77);
        assert(out[2] == WC_STATUS_BUSY);

        uint8_t resp[WC_PAYLOAD_SIZE] = {0};
        resp[0] = (uint8_t)(allowed[i] | WC_RESPONSE_FLAG);
        resp[1] = req[1];
        send_response(&c, (uint8_t)(i + 1U), resp, 160 + i * 8U);
        assert(wc_take_response(&c, out));
        assert(memcmp(out, resp, WC_PAYLOAD_SIZE) == 0);
    }
}

static void test_timeout_error_and_same_tid_retry(void)
{
    wc_transport_t c;
    wc_init(&c);
    activate(&c, 10);
    uint8_t req[WC_PAYLOAD_SIZE];
    memset(req, 0, sizeof(req));
    req[0] = WC_CMD_WRITE;
    req[1] = 0x33;
    req[2] = 0x5A;
    assert(wc_host_submit(&c, req, 10));

    uint8_t poll[WC_FRAGMENT_SIZE];
    make_poll(poll);
    wc_spi_complete(&c, poll, 2009);
    uint8_t out[WC_PAYLOAD_SIZE];
    assert(!wc_take_response(&c, out));
    wc_spi_complete(&c, poll, 2010);
    assert(wc_take_response(&c, out));
    assert(out[0] == (WC_CMD_WRITE | WC_RESPONSE_FLAG));
    assert(out[1] == 0x33 && out[2] == WC_STATUS_TIMEOUT);

    assert(wc_host_submit(&c, req, 3000));
    uint8_t mosi[WC_FRAGMENT_SIZE];
    wc_spi_prepare(&c, mosi);
    assert(mosi[0] == WC_MAGIC_REQUEST && mosi[1] == 1 && mosi[2] == 0);
    assert(wc_fragment_crc_ok(mosi));
    uint8_t resp[WC_PAYLOAD_SIZE] = {0};
    resp[0] = (uint8_t)(WC_CMD_WRITE | WC_RESPONSE_FLAG);
    resp[1] = 0x33;
    resp[2] = WC_STATUS_OK;
    resp[7] = 0x99;
    send_response(&c, 1, resp, 3010);
    assert(wc_take_response(&c, out));
    assert(memcmp(out, resp, WC_PAYLOAD_SIZE) == 0);

    uint8_t next[WC_PAYLOAD_SIZE] = {0};
    next[0] = WC_CMD_READ;
    next[1] = 0x44;
    assert(wc_host_submit(&c, next, 3100));
    wc_spi_prepare(&c, mosi);
    assert(mosi[0] == WC_MAGIC_REQUEST && mosi[1] == 2);
}

static void test_tick_timeout_and_tid_wrap(void)
{
    wc_transport_t c;
    wc_init(&c);
    activate(&c, 0);
    uint8_t req[WC_PAYLOAD_SIZE] = {0};
    req[0] = WC_CMD_INFO;
    req[1] = 7;
    assert(wc_host_submit(&c, req, 50));
    wc_tick(&c, 2049);
    uint8_t out[WC_PAYLOAD_SIZE];
    assert(!wc_take_response(&c, out));
    wc_tick(&c, 2050);
    assert(wc_take_response(&c, out));
    assert(out[0] == (WC_CMD_INFO | WC_RESPONSE_FLAG) && out[1] == 7);
    assert(out[2] == WC_STATUS_TIMEOUT);

    c.next_tid = 0xFF;
    uint8_t r1[WC_PAYLOAD_SIZE] = {0};
    r1[0] = WC_CMD_INFO;
    r1[1] = 1;
    assert(wc_host_submit(&c, r1, 3000));
    uint8_t mosi[WC_FRAGMENT_SIZE];
    wc_spi_prepare(&c, mosi);
    assert(mosi[1] == 0xFF);
    uint8_t resp[WC_PAYLOAD_SIZE] = {0};
    resp[0] = (uint8_t)(WC_CMD_INFO | WC_RESPONSE_FLAG);
    resp[1] = 1;
    send_response(&c, 0xFF, resp, 3010);
    assert(wc_take_response(&c, out));

    r1[1] = 2;
    assert(wc_host_submit(&c, r1, 3020));
    wc_spi_prepare(&c, mosi);
    assert(mosi[1] == 1);
    send_response(&c, 1, resp, 3030); /* stale seq in response must be rejected */
    assert(!wc_take_response(&c, out));

    /* The mismatch above invalidated the response, so retry after timeout. */
    wc_tick(&c, 3020 + WC_SPI_TIMEOUT_MS);
    assert(wc_take_response(&c, out));
    assert(out[2] == WC_STATUS_TIMEOUT && out[1] == 2);
    resp[1] = 2;
    assert(wc_host_submit(&c, r1, 6000));
    wc_spi_prepare(&c, mosi);
    assert(mosi[1] == 1);
    send_response(&c, 1, resp, 6010);
    assert(wc_take_response(&c, out));
    assert(out[0] == (WC_CMD_INFO | WC_RESPONSE_FLAG) && out[1] == 2);

    uint8_t r2[WC_PAYLOAD_SIZE] = {0};
    r2[0] = WC_CMD_BUTTON;
    r2[1] = 3;
    assert(wc_host_submit(&c, r2, 6020));
    wc_spi_prepare(&c, mosi);
    assert(mosi[1] == 2);
}

static void test_mixed_and_corrupt_frames(void)
{
    wc_transport_t c;
    wc_init(&c);
    uint8_t badpoll[WC_FRAGMENT_SIZE];
    make_poll(badpoll);
    badpoll[1] = 1;
    badpoll[11] = hitbox_crc8_maxim(badpoll, WC_FRAGMENT_SIZE - 1U);
    wc_spi_complete(&c, badpoll, 1);
    assert(!wc_session_active(&c));
    make_poll(badpoll);
    badpoll[11] ^= 1U;
    wc_spi_complete(&c, badpoll, 2);
    assert(!wc_session_active(&c));
    activate(&c, 3);

    uint8_t req[WC_PAYLOAD_SIZE] = {0};
    req[0] = WC_CMD_READ;
    req[1] = 0x55;
    assert(wc_host_submit(&c, req, 4));

    uint8_t resp[WC_PAYLOAD_SIZE];
    memset(resp, 0, sizeof(resp));
    resp[0] = (uint8_t)(WC_CMD_READ | WC_RESPONSE_FLAG);
    resp[1] = 0x55;
    for (unsigned i = 2; i < WC_PAYLOAD_SIZE; ++i) resp[i] = (uint8_t)i;

    /* Bad CRC is ignored. */
    uint8_t f[WC_FRAGMENT_SIZE];
    make_response_fragment(f, 1, 0, resp);
    f[11] ^= 0x80U;
    wc_spi_complete(&c, f, 5);

    /* Wrong command/seq in fragment zero clears partial assembly. */
    uint8_t bad0[WC_PAYLOAD_SIZE];
    memcpy(bad0, resp, sizeof(bad0));
    bad0[0] = (uint8_t)(WC_CMD_WRITE | WC_RESPONSE_FLAG);
    make_response_fragment(f, 1, 0, resp);
    wc_spi_complete(&c, f, 6);
    make_response_fragment(f, 1, 1, resp);
    wc_spi_complete(&c, f, 7);
    make_response_fragment(f, 1, 0, bad0);
    wc_spi_complete(&c, f, 8);
    uint8_t out[WC_PAYLOAD_SIZE];
    assert(!wc_take_response(&c, out));

    /* Collect valid fragments, interleave stale tid and duplicate fragments. */
    for (unsigned i = 0; i < 4; ++i) {
        make_response_fragment(f, 1, (uint8_t)i, resp);
        wc_spi_complete(&c, f, 20 + i);
    }
    uint8_t stale[WC_PAYLOAD_SIZE];
    memset(stale, 0xEE, sizeof(stale));
    stale[0] = (uint8_t)(WC_CMD_READ | WC_RESPONSE_FLAG);
    stale[1] = 0x55;
    for (unsigned i = 4; i < 8; ++i) {
        make_response_fragment(f, 2, (uint8_t)i, stale);
        wc_spi_complete(&c, f, 30 + i);
    }
    make_response_fragment(f, 1, 2, resp);
    wc_spi_complete(&c, f, 40);
    for (unsigned i = 4; i < 8; ++i) {
        make_response_fragment(f, 1, (uint8_t)i, resp);
        wc_spi_complete(&c, f, 41 + i);
    }
    assert(wc_take_response(&c, out));
    assert(memcmp(out, resp, WC_PAYLOAD_SIZE) == 0);

    /* Stale responses after completion are ignored until a new tid appears. */
    make_response_fragment(f, 1, 0, resp);
    wc_spi_complete(&c, f, 60);
    assert(!wc_take_response(&c, out));
    uint8_t req2[WC_PAYLOAD_SIZE] = {0};
    req2[0] = WC_CMD_INFO;
    req2[1] = 9;
    assert(wc_host_submit(&c, req2, 70));
    make_response_fragment(f, 1, 0, resp);
    wc_spi_complete(&c, f, 71);
    assert(!wc_take_response(&c, out));
}

static void test_session_game_frame_idle_and_usb_reset(void)
{
    wc_transport_t c;
    wc_init(&c);
    activate(&c, 1000);
    assert(wc_pauses_game(&c));
    uint8_t req[WC_PAYLOAD_SIZE] = {0};
    req[0] = WC_CMD_INFO;
    req[1] = 1;
    assert(wc_host_submit(&c, req, 1010));
    uint8_t resp[WC_PAYLOAD_SIZE] = {0};
    resp[0] = (uint8_t)(WC_CMD_INFO | WC_RESPONSE_FLAG);
    resp[1] = 1;
    send_response(&c, 1, resp, 1020);
    uint8_t out[WC_PAYLOAD_SIZE];
    assert(wc_take_response(&c, out));
    wc_tick(&c, 1010 + WC_SESSION_IDLE_MS - 1U);
    assert(wc_session_active(&c));
    wc_tick(&c, 1010 + WC_SESSION_IDLE_MS);
    assert(!wc_session_active(&c));
    assert(wc_pauses_game(&c));
    uint8_t poll[WC_FRAGMENT_SIZE];
    make_poll(poll);
    wc_spi_complete(&c, poll, 70000);
    assert(!wc_session_active(&c));
    assert(!wc_host_submit(&c, req, 70001));
    assert(wc_take_response(&c, out));
    assert(out[2] == WC_STATUS_REJECTED);

    wc_note_game_frame(&c, 70100);
    assert(!wc_pauses_game(&c));
    wc_spi_complete(&c, poll, 70200);
    assert(wc_session_active(&c));

    /* Game frame ends a live session and aborts its pending request. */
    assert(wc_host_submit(&c, req, 70300));
    wc_note_game_frame(&c, 70400);
    assert(!wc_session_active(&c));
    assert(wc_take_response(&c, out));
    assert(out[0] == (WC_CMD_INFO | WC_RESPONSE_FLAG) && out[1] == 1);
    assert(out[2] == WC_STATUS_TIMEOUT);

    /* A fresh beacon must work even if the PC enumerates during the window. */
    wc_spi_complete(&c, poll, 70500);
    assert(wc_host_submit(&c, req, 70501));
    uint8_t interrupted_tid = c.tid;
    wc_usb_reset(&c, 70510);
    assert(!wc_session_active(&c));
    assert(!wc_take_response(&c, out));
    wc_spi_complete(&c, poll, 70520);
    assert(wc_session_active(&c));
    assert(wc_host_submit(&c, req, 70530));
    wc_spi_prepare(&c, poll);
    assert(poll[1] != interrupted_tid && poll[1] != 0);
    wc_note_game_frame(&c, 70600);
    assert(!wc_pauses_game(&c));
    make_poll(poll);
    wc_spi_complete(&c, poll, 70610);
    assert(wc_session_active(&c));
}

int main(void)
{
    test_fragment_roundtrip_and_reassembly();
    test_reject_commands_and_busy();
    test_timeout_error_and_same_tid_retry();
    test_tick_timeout_and_tid_wrap();
    test_mixed_and_corrupt_frames();
    test_session_game_frame_idle_and_usb_reset();
    return 0;
}
