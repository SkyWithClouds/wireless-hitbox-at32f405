# AGENTS.md — `wireless-hitbox-at32f405`

You are working directly inside **`SkyWithClouds/wireless-hitbox-at32f405`**.
All development, building, testing, and artifact packaging must run on GitHub (`ubuntu-latest` GitHub Actions using `gcc-arm-none-eabi` + CMake + Ninja), not via local manual builds.

## Companion Repository & Shared Protocol Parity
- Companion repo: `SkyWithClouds/wireless-hitbox-nrf52840`
- **`common/protocol.h`** and **`tests/test_protocol.c`** MUST remain **byte-for-byte compatible** with the nRF52840 repository (`HITBOX_PROTOCOL_VERSION = 1`, `SPI_FRAME_SIZE = 12`, `PACKET_MAGIC_BYTE = 0xA5`, CRC-8/MAXIM). Do NOT change wire layout, bitfields, or CRC polynomial without coordinating both repos.

## Frozen Hardware & Electrical Laws (`PCB4_1`, Read `docs/SPEC_OVERVIEW.md` first)
1. **MCU & Clocking**:
   - `AT32F405CCT7` (LQFP48, 216 MHz Cortex-M4F, 256 KB Flash, 102 KB SRAM).
   - **Mandatory 12 MHz HEXT** on `PF0/PF1` (required for `OTGHS` PHY & HS DFU); `Pin 25 (OTGHS1_R)` has external `12kΩ 1%`.
2. **CRITICAL LAW — `PA9 (VBUS_DET)` Silent Mode**:
   - `PA9` senses `J1` Type-C 5V via 1:1 divider (~2.5V when plugged).
   - **When `VBUS_DET == LOW`** (e.g., user plugged only the `SuperMini` USB port to flash nRF UF2), **`AT32` MUST stay silent**: do NOT attach `OTGHS1` USB Device, and keep `PA8 (USB_HOST_EN)` LOW / Hi-Z (never enable `U6 MT9700`).
3. **Dual USB Stack (CherryUSB Device + TinyUSB FIFO Host)**:
   - **PC Mode (default)**: `OTGHS1` (Pin 26/27) enumerates **USB 2.0 High-Speed 8 kHz** (`bInterval = 1`, 125 µs) HID Gamepad / XInput.
   - **PS5 / Console Mode (toggled via `PA0 BTN_MODE`)**: `OTGHS1` **MUST downgrade to USB Full-Speed (1000 Hz)** descriptor — NEVER send 8 kHz reports to PS5. Simultaneously enable `OTGFS` (`PA11/PA12`) as **USB Host** + assert `PA8 (USB_HOST_EN)` for PS4/PS5/Xbox auth dongle passthrough.
   - Status LEDs (active low): `PC13 = LED_RF`, `PB12 = LED_MODE`.
4. **6-Wire SPI1 Master (`≤ 8 MHz`)**:
   - `PA4 = SPI_CS_N`, `PA5 = SPI_SCK`, `PA6 = SPI_MISO`, `PA7 = SPI_MOSI`.
   - `PB0 = RF_IRQ` (EXTI input from `nRF P1.00`, triggers immediate SPI read).
   - `PB1 = SYNC_SOF` (output 125 µs USB HS SOF pulse to `nRF P0.11`).
   - Do NOT reassign or swap any `PCB4_1` pin.

## Build Targets & CI Requirements
- Toolchain: `gcc-arm-none-eabi` + CMake + Ninja on `ubuntu-latest`.
- Bootloader: CherryUF2 on `OTGHS1` (`J1` Type-C), double-tap `NRST` (`SW1`) for drag-and-drop `.uf2` updates; include CherryUF2-offset `.ld` linker script and `uf2conv.py` (or equivalent).
- Deliverable: `v2_rx_at32f405_8k.uf2` (plus `.bin`/`.hex`, and CherryUF2 bootloader binary + flashing guide).
- Extend `.github/workflows/build-at32f405.yml` so every push runs `tests/test_protocol.c` AND builds all AT32 targets on `ubuntu-latest`, uploading downloadable Artifacts. Keep the workflow green on every commit.

## PCB4_1 USB stack decision

J1 OTGHS1 uses CherryUSB Device. J2 OTGFS1 on PA11/PA12 uses TinyUSB Host with DWC2 FIFO interrupts and DMA disabled. PC mode gates the FS controller clock, disables its NVIC interrupt and holds PA8 low. Only console mode with PA9 high can enable J2. PA9 falling disconnects J1 and clears PA8. Initial bench acceptance uses a PC for both negotiated speeds. Console and authenticator compatibility require separate evidence.
