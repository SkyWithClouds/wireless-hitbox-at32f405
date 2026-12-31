#include "wireless_config.h"
#include <string.h>

static void queue_error(wc_transport_t *c, uint8_t cmd, uint8_t seq, uint8_t status)
{
    memset(c->host_resp, 0, WC_PAYLOAD_SIZE);
    c->host_resp[0] = (uint8_t)(cmd | WC_RESPONSE_FLAG);
    c->host_resp[1] = seq;
    c->host_resp[2] = status;
    c->response_ready = true;
}

static void timeout_pending(wc_transport_t *c)
{
    if (!c->pending) {
        return;
    }
    c->pending = false;
    c->resp_mask = 0;
    c->last_timed_out = true;
    queue_error(c, c->req[0], c->req[1], WC_STATUS_TIMEOUT);
}

void wc_init(wc_transport_t *c)
{
    if (c == NULL) {
        return;
    }
    memset(c, 0, sizeof(*c));
    c->next_tid = 1U;
}

bool wc_host_submit(wc_transport_t *c, const uint8_t req[WC_PAYLOAD_SIZE], uint32_t now_ms)
{
    if (c == NULL || req == NULL) {
        return false;
    }
    if (c->session_active) {
        c->session_last_activity_ms = now_ms;
    }
    if (!wc_cmd_allowed(req[0])) {
        queue_error(c, req[0], req[1], WC_STATUS_REJECTED);
        return false;
    }
    if (!c->session_active || c->suppress_until_game) {
        queue_error(c, req[0], req[1], WC_STATUS_REJECTED);
        return false;
    }
    if (c->pending) {
        queue_error(c, req[0], req[1], WC_STATUS_BUSY);
        return false;
    }
    if (c->response_ready) {
        return false;
    }

    bool retry_same = c->last_timed_out && c->last_valid &&
                      memcmp(req, c->last_req, WC_PAYLOAD_SIZE) == 0;
    if (retry_same) {
        c->tid = c->last_tid;
    } else {
        uint8_t t = c->next_tid;
        if (t == 0U) {
            t = 1U;
        }
        c->tid = t;
        t = (uint8_t)(t + 1U);
        if (t == 0U) {
            t = 1U;
        }
        c->next_tid = t;
        memcpy(c->last_req, req, WC_PAYLOAD_SIZE);
        c->last_tid = c->tid;
        c->last_valid = true;
    }

    memcpy(c->req, req, WC_PAYLOAD_SIZE);
    c->pending = true;
    c->last_timed_out = false;
    c->send_index = 0;
    c->resp_mask = 0;
    c->request_start_ms = now_ms;
    return true;
}

bool wc_take_response(wc_transport_t *c, uint8_t out[WC_PAYLOAD_SIZE])
{
    if (c == NULL || out == NULL || !c->response_ready) {
        return false;
    }
    memcpy(out, c->host_resp, WC_PAYLOAD_SIZE);
    c->response_ready = false;
    return true;
}

void wc_spi_prepare(const wc_transport_t *c, uint8_t out[WC_FRAGMENT_SIZE])
{
    if (out == NULL) {
        return;
    }
    if (c == NULL || !c->pending) {
        memset(out, 0, WC_FRAGMENT_SIZE);
        return;
    }
    uint8_t data[WC_FRAGMENT_DATA_SIZE];
    memcpy(data, &c->req[(unsigned)c->send_index * WC_FRAGMENT_DATA_SIZE],
           WC_FRAGMENT_DATA_SIZE);
    wc_fragment_encode(out, WC_MAGIC_REQUEST, c->tid, c->send_index, data);
}

void wc_spi_complete(wc_transport_t *c, const uint8_t in[WC_FRAGMENT_SIZE], uint32_t now_ms)
{
    if (c == NULL || in == NULL) {
        return;
    }

    if (wc_poll_fragment_ok(in)) {
        if (!c->suppress_until_game) {
            if (!c->session_active) {
                c->session_active = true;
                c->session_last_activity_ms = now_ms;
            }
        }
    } else if (wc_fragment_crc_ok(in) && in[0] == WC_MAGIC_RESPONSE) {
        const uint8_t tid = in[1];
        const uint8_t index = in[2];
        if (!c->suppress_until_game) {
            if (!c->session_active) {
                c->session_active = true;
                c->session_last_activity_ms = now_ms;
            }
            if (c->pending && index < WC_FRAGMENT_COUNT && tid == c->tid) {
                const uint8_t *data = &in[3];
                bool accept = true;
                if (index == 0U) {
                    if (data[0] != (uint8_t)(c->req[0] | WC_RESPONSE_FLAG) ||
                        data[1] != c->req[1]) {
                        accept = false;
                    }
                }
                if (accept) {
                    memcpy(&c->resp[(unsigned)index * WC_FRAGMENT_DATA_SIZE], data,
                           WC_FRAGMENT_DATA_SIZE);
                    c->resp_mask = (uint8_t)(c->resp_mask | (1U << index));
                    if (c->resp_mask == 0xFFU) {
                        if (c->resp[0] == (uint8_t)(c->req[0] | WC_RESPONSE_FLAG) &&
                            c->resp[1] == c->req[1]) {
                            memcpy(c->host_resp, c->resp, WC_PAYLOAD_SIZE);
                            c->response_ready = true;
                            c->pending = false;
                            c->last_timed_out = false;
                        }
                        c->resp_mask = 0;
                    }
                } else {
                    c->resp_mask = 0;
                }
            }
        }
    }

    if (c->pending) {
        c->send_index = (uint8_t)((c->send_index + 1U) & (WC_FRAGMENT_COUNT - 1U));
        if ((uint32_t)(now_ms - c->request_start_ms) >= WC_SPI_TIMEOUT_MS) {
            timeout_pending(c);
        }
    }
}

void wc_note_game_frame(wc_transport_t *c, uint32_t now_ms)
{
    (void)now_ms;
    if (c == NULL) {
        return;
    }
    c->suppress_until_game = false;
    if (c->session_active) {
        c->session_active = false;
        if (c->pending) {
            timeout_pending(c);
        }
        c->resp_mask = 0;
    }
}

void wc_tick(wc_transport_t *c, uint32_t now_ms)
{
    if (c == NULL) {
        return;
    }
    if (c->pending &&
        (uint32_t)(now_ms - c->request_start_ms) >= WC_SPI_TIMEOUT_MS) {
        timeout_pending(c);
    }
    if (c->session_active &&
        (uint32_t)(now_ms - c->session_last_activity_ms) >= WC_SESSION_IDLE_MS) {
        c->session_active = false;
        c->suppress_until_game = true;
        if (c->pending) {
            timeout_pending(c);
        }
        c->response_ready = false;
        c->resp_mask = 0;
    }
}

void wc_usb_reset(wc_transport_t *c, uint32_t now_ms)
{
    (void)now_ms;
    if (c == NULL) {
        return;
    }
    /* A fresh poll may arrive before the first game packet after USB reset. */
    c->suppress_until_game = false;
    c->pending = false;
    c->response_ready = false;
    c->session_active = false;
    c->last_timed_out = false;
    c->last_valid = false;
    c->resp_mask = 0;
}

bool wc_session_active(const wc_transport_t *c)
{
    return c != NULL && c->session_active;
}

bool wc_pauses_game(const wc_transport_t *c)
{
    return c != NULL && (c->session_active || c->suppress_until_game);
}
