#include <stdbool.h>
#include "xusb_descriptors.h"
#include "xinput_report.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

static const uint8_t *find_descriptor(const uint8_t *buf, size_t len, uint8_t type,
                                      unsigned ordinal)
{
    size_t pos = 0;
    while (pos + 2 <= len) {
        uint8_t size = buf[pos];
        assert(size >= 2 && pos + size <= len);
        if (buf[pos + 1] == type) {
            if (ordinal == 0) {
                return buf + pos;
            }
            --ordinal;
        }
        pos += size;
    }
    return NULL;
}

int main(void)
{
    assert(sizeof(xusb_dev) == 18);
    assert(xusb_dev[8] == 0xFE && xusb_dev[9] == 0xCA); /* CAFE */
    assert(xusb_dev[10] == 0x87 && xusb_dev[11] == 0x52); /* 5287 */
    assert(xusb_dev[4] == 0 && xusb_dev[5] == 0 && xusb_dev[6] == 0);
    assert(xusb_dev[17] == 1);

    assert(sizeof(xusb_cfg) == XUSB_CONFIG_TOTAL);
    assert(xusb_cfg[0] == 9 && xusb_cfg[1] == 2);
    unsigned total = (unsigned)xusb_cfg[2] | ((unsigned)xusb_cfg[3] << 8);
    assert(total == sizeof(xusb_cfg));
    assert(xusb_cfg[4] == 2);
    for (size_t i = 0; i < sizeof(xusb_cfg); ++i) {
        if (i != 1) assert(xusb_cfg[i] == xusb_other[i]);
    }
    assert(xusb_other[1] == 7);

    const uint8_t *itf0 = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 4, 0);
    const uint8_t *itf1 = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 4, 1);
    assert(itf0 && itf1);
    assert(itf0[2] == 0 && itf0[3] == 0 && itf0[4] == 2);
    assert(itf0[5] == 0xFF && itf0[6] == 0x5D && itf0[7] == 1);
    assert(itf1[2] == 1 && itf1[3] == 0 && itf1[4] == 2);
    assert(itf1[5] == 3 && itf1[6] == 0 && itf1[7] == 0);

    const uint8_t *hid = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 0x21, 1);
    const uint8_t *xusb = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 0x21, 0);
    assert(hid && xusb);
    assert(hid[0] == 9 && hid[7] == WHID_REPORT_DESC_LEN && hid[8] == 0);
    assert(hid[3] == 0x11 && hid[4] == 0x01);
    assert(xusb[0] == 17 && xusb[6] == 0x81 && xusb[7] == 20);

    const uint8_t *ep_in_xusb = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 5, 0);
    const uint8_t *ep_out_xusb = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 5, 1);
    const uint8_t *ep_in_hid = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 5, 2);
    const uint8_t *ep_out_hid = find_descriptor(xusb_cfg, sizeof(xusb_cfg), 5, 3);
    assert(ep_in_xusb && ep_out_xusb && ep_in_hid && ep_out_hid);
    assert(ep_in_xusb[2] == 0x81 && ep_in_xusb[3] == 3 && ep_in_xusb[4] == 32 && ep_in_xusb[6] == 1);
    assert(ep_out_xusb[2] == 0x02 && ep_out_xusb[3] == 3 && ep_out_xusb[4] == 32 && ep_out_xusb[6] == 1);
    assert(ep_in_hid[2] == 0x83 && ep_in_hid[3] == 3 && ep_in_hid[4] == 64 && ep_in_hid[6] == 1);
    assert(ep_out_hid[2] == 0x03 && ep_out_hid[3] == 3 && ep_out_hid[4] == 64 && ep_out_hid[6] == 1);

    /* Report descriptor: usage page FF00, usage 1, 64-byte input/output, no report ID. */
    assert(sizeof(whid_report_desc) == 25);
    assert(whid_report_desc[0] == 0x06 && whid_report_desc[1] == 0x00 &&
           whid_report_desc[2] == 0xFF);
    assert(whid_report_desc[3] == 0x09 && whid_report_desc[4] == 0x01);
    bool has_input_64 = false, has_output_64 = false, has_report_id = false;
    unsigned report_size = 0, report_count = 0;
    for (size_t i = 0; i < sizeof(whid_report_desc);) {
        uint8_t header = whid_report_desc[i++];
        unsigned n = header & 3U;
        if (n == 3U) n = 4U;
        unsigned value = 0;
        for (unsigned b = 0; b < n; ++b) {
            value |= (unsigned)whid_report_desc[i++] << (8U * b);
        }
        switch (header & 0xFCU) {
        case 0x74: report_size = value; break;
        case 0x94: report_count = value; break;
        case 0x84: if (header == 0x85) has_report_id = true; break;
        case 0x80:
            if (header == 0x81 && report_size == 8U && report_count == 64U) {
                has_input_64 = true;
            }
            break;
        case 0x90:
            if (header == 0x91 && report_size == 8U && report_count == 64U) {
                has_output_64 = true;
            }
            break;
        default: break;
        }
    }
    assert(!has_report_id && has_input_64 && has_output_64);

    assert(sizeof(xusb_os) == 18);
    assert(memcmp(&xusb_os[2], "M\0S\0F\0T\0" "1\0" "0\0" "0\0", 14) == 0);
    assert(xusb_os[16] == 0x20 && xusb_os[17] == 0);

    assert(sizeof(xusb_compat) == 40);
    assert(xusb_compat[0] == 40 && xusb_compat[2] == 0 && xusb_compat[3] == 0);
    assert(xusb_compat[6] == 4 && xusb_compat[8] == 1);
    assert(xusb_compat[16] == 0 && xusb_compat[17] == 1);
    assert(memcmp(&xusb_compat[18], "XUSB10\0\0", 8) == 0);
    for (size_t i = 26; i < 40; ++i) assert(xusb_compat[i] == 0);

    uint8_t report[20];
    xusb_report(report, (1U << 18) | (1U << 14) | 0x11U);
    assert(report[0] == 0 && report[1] == 20 && report[2] == 0x11 && report[3] == 0x10);
    assert(report[6] == 255 && report[7] == 127);
    return 0;
}
