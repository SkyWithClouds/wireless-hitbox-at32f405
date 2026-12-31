The default PCB4_1 image exposes 23 independent HID buttons. For a Windows game that requires the XInput API, flash the optional v2_rx_at32f405_xinput.uf2 from its separate artifact. Both images use the same PA9 interlock, SW3 mode switch and 6.75 MHz bridge. The PC XInput image enumerates as VID:PID `CAFE:5287`, interface 0 as XUSB10 (20-byte reports, bInterval=1, MS OS compatible ID `XUSB10`) and interface 1 as vendor HID (`FF00`/usage `01`, 64-byte IN/OUT, no report ID) for WebHID configuration. Keep the console/host-mode downgrade and PA9/PA8 interlock unchanged. Verify xusb driver binding, the composite interfaces and real interrupt transactions on Windows with a USB analyzer.

Up/Down/Left/Right map to D-pad. A1..A4 are A/B/X/Y. A5..A10 are LB/RB/LT/RT/LS/RS. A11..A14 drive positive LX/LY/RX/RY independently. F1/F2/F3 control Start/Back/Guide; XUSB10 has no touchpad-click or capture field for F4/F5. Tournament lock clears all five function bits before mapping. The alternate prototype uses a separate PID to avoid Windows descriptor caching. Production needs assigned USB IDs.

## Wireless configuration transport

Keyboard configuration is activated on the keyboard side in NORMAL mode by holding physical Left+Right+Up (bits 2, 3 and 0) for 3 seconds. The receiver pauses game reports (neutral XInput/HID reports) while the bridge carries the wireless configuration session. A session ends after 60 s without a new host command, on USB disconnect/reconnect, or when normal game frames resume.

The WebHID OUT report is a 64-byte wired-protocol packet (`byte0 = command`, `byte1 = sequence`, `byte2 = status` in responses). Commands 1 (info), 2 (read), 3 (write), 4 (button) and 8 (telemetry) are forwarded; every other command is rejected with `cmd|0x80`, the same sequence and status 7, without touching pairing/erase/reboot. The 64-byte request/response is split into eight 12-byte SPI fragments:

```
[magic, tid, index, data0..data7, crc8_maxim(first 11 bytes)]
magic 0xC0 = bridge poll (remaining fields zero + CRC)
magic 0xC1 = AT32 request fragment
magic 0xC2 = bridge response fragment
```

Each pending request uses a non-zero 8-bit transaction ID. Fragments cycle through index 0..7 on the MOSI half of every SPI poll, and the bridge returns the last response until a new request arrives. Responses are accepted only when CRC, index, transaction ID and response `cmd|0x80`/`seq` all match the outstanding request. A 2 s timeout returns status 8 (`cmd|0x80`, same sequence); retrying the identical 64-byte host packet reuses the same transaction ID so a bridge that already executed a write returns its cached response instead of executing the write again. Write/readback stays transparent and takes effect when the configuration session exits.

## Host C tests

CI runs the root CMake test suite (`ctest --test-dir build`), which includes:

- `wireless_spi_config_framing_timeout_retry`: fragment packing/CRC, 8-fragment reassembly, command allow-list rejection, busy replies, 2 s timeout error, same-TID retry, stale/mixed/corrupt response rejection, 60 s idle timeout and USB reset recovery.
- `xinput_composite_descriptors_msos_webhid`: composite VID/PID, two-interface configuration and endpoint sizes, WebHID 64-byte IN/OUT without report ID, MS OS string/compat descriptor and XUSB10 binding data.
