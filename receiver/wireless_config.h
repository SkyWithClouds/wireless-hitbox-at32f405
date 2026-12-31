#ifndef HITBOX_WIRELESS_CONFIG_H
#define HITBOX_WIRELESS_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "protocol.h"

/* Wired-configuration compatibility bridge carried over the 12-byte SPI link. */
#define WC_PAYLOAD_SIZE          64U
#define WC_FRAGMENT_SIZE         12U
#define WC_FRAGMENT_COUNT        8U
#define WC_FRAGMENT_DATA_SIZE    8U

#define WC_MAGIC_POLL            0xC0U /* bridge -> AT32 idle poll */
#define WC_MAGIC_REQUEST         0xC1U /* AT32 -> bridge request */
#define WC_MAGIC_RESPONSE        0xC2U /* bridge -> AT32 response */

#define WC_SPI_TIMEOUT_MS        2000U
#define WC_SESSION_IDLE_MS       60000U

#define WC_CMD_INFO              1U
#define WC_CMD_READ              2U
#define WC_CMD_WRITE             3U
#define WC_CMD_BUTTON            4U
#define WC_CMD_TELEMETRY         8U
#define WC_RESPONSE_FLAG         0x80U

/* Wired packets use byte 0 for the command, byte 1 for the sequence number
 * and byte 2 for the completion status.  Only cmd/seq are interpreted by the
 * receiver; the rest of the 64-byte payload is forwarded verbatim. */
#define WC_STATUS_OK             0U
#define WC_STATUS_REJECTED       7U
#define WC_STATUS_TIMEOUT        8U
#define WC_STATUS_BUSY           6U

typedef struct {
    bool pending;
    bool response_ready;
    bool session_active;
    bool suppress_until_game;
    bool last_timed_out;
    bool last_valid;
    uint8_t next_tid;
    uint8_t tid;
    uint8_t send_index;
    uint8_t resp_mask;
    uint8_t req[WC_PAYLOAD_SIZE];
    uint8_t last_req[WC_PAYLOAD_SIZE];
    uint8_t last_tid;
    uint8_t resp[WC_PAYLOAD_SIZE];
    uint8_t host_resp[WC_PAYLOAD_SIZE];
    uint32_t request_start_ms;
    uint32_t session_last_activity_ms;
} wc_transport_t;

static inline void wc_fragment_encode(uint8_t out[WC_FRAGMENT_SIZE], uint8_t magic,
                                      uint8_t tid, uint8_t index,
                                      const uint8_t data[WC_FRAGMENT_DATA_SIZE])
{
    out[0] = magic;
    out[1] = tid;
    out[2] = index;
    for (unsigned i = 0; i < WC_FRAGMENT_DATA_SIZE; ++i) {
        out[3U + i] = data[i];
    }
    out[11] = hitbox_crc8_maxim(out, WC_FRAGMENT_SIZE - 1U);
}

static inline bool wc_fragment_crc_ok(const uint8_t in[WC_FRAGMENT_SIZE])
{
    return hitbox_crc8_maxim(in, WC_FRAGMENT_SIZE - 1U) == in[WC_FRAGMENT_SIZE - 1U];
}

static inline bool wc_poll_fragment_ok(const uint8_t in[WC_FRAGMENT_SIZE])
{
    if (!wc_fragment_crc_ok(in) || in[0] != WC_MAGIC_POLL) {
        return false;
    }
    for (unsigned i = 1; i < WC_FRAGMENT_SIZE - 1U; ++i) {
        if (in[i] != 0U) {
            return false;
        }
    }
    return true;
}

static inline bool wc_cmd_allowed(uint8_t cmd)
{
    return cmd == WC_CMD_INFO || cmd == WC_CMD_READ || cmd == WC_CMD_WRITE ||
           cmd == WC_CMD_BUTTON || cmd == WC_CMD_TELEMETRY;
}

void wc_init(wc_transport_t *c);
bool wc_host_submit(wc_transport_t *c, const uint8_t req[WC_PAYLOAD_SIZE], uint32_t now_ms);
bool wc_take_response(wc_transport_t *c, uint8_t out[WC_PAYLOAD_SIZE]);
void wc_spi_prepare(const wc_transport_t *c, uint8_t out[WC_FRAGMENT_SIZE]);
void wc_spi_complete(wc_transport_t *c, const uint8_t in[WC_FRAGMENT_SIZE], uint32_t now_ms);
void wc_note_game_frame(wc_transport_t *c, uint32_t now_ms);
void wc_tick(wc_transport_t *c, uint32_t now_ms);
void wc_usb_reset(wc_transport_t *c, uint32_t now_ms);
bool wc_session_active(const wc_transport_t *c);
bool wc_pauses_game(const wc_transport_t *c);

#endif /* HITBOX_WIRELESS_CONFIG_H */
