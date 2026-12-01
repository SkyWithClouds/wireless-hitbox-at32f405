# wireless-hitbox-at32f405

V2 一体式 8kHz 无线 Hitbox 项目 **AT32F405CCT7 接收端主控固件仓库**（与 [`wireless-hitbox-nrf52840`](https://github.com/SkyWithClouds/wireless-hitbox-nrf52840) 配套）。

## 仓库职责与最终产物

1. **`v2_rx_at32f405_8k.uf2`** —— 8K 无线接收器（已冻结 `PCB4_1`）AT32F405 主控固件：
   - **PC 模式（默认）**：`OTGHS1` 枚举 **USB 2.0 High-Speed 8kHz**（`bInterval = 1`，125 µs），支持 HID Gamepad / XInput；
   - **PS5 / 主机模式**：`OTGHS1` **强制降级为 USB Full-Speed 1kHz**（严禁向 PS5 发 8kHz），`OTGFS`（`PA11/PA12`）作为 USB Host 挂载 USB-A 验证器（`PA8` 使能 `MT9700` 340 mA 限流开关）执行鉴权透传；
   - **6 线高速 SPI1 Master（≤ 8 MHz）**：与 `SuperMini nRF52840` 通信，`PB0 (RF_IRQ)` EXTI 中断立刻拉取新包，`PB1 (SYNC_SOF)` 输出 125 µs SOF 同步脉冲；
   - **电气铁律**：上电与运行期间读取 `PA9 (VBUS_DET)`，仅插模组小口刷 UF2（`VBUS_DET = LOW`）时 **AT32 必须保持静默**（不挂接 `OTGHS1`、保持 `PA8` 低电平/高阻）。

2. **CherryUF2 Bootloader 支持**：
   - 适配 `AT32F405CCT7`（256 KB Flash / 102 KB SRAM，12 MHz 外部晶振）的链接脚本偏移，以及首次按住 `BOOT0` 走 DFU 刷入 CherryUF2、日常双击 `NRST` 在主 Type-C 口拖拽 `.uf2` 升级的操作说明。

## 目录结构

```text
├── .github/workflows/build-at32f405.yml   # GitHub Actions 协议测试与 ARM GCC 固件构建
├── AGENTS.md                              # 面向自动化编码代理的仓内工程约束
├── common/protocol.h                      # 12 字节共享线格式与 CRC-8/MAXIM（与 nRF 仓完全一致）
├── docs/SPEC_OVERVIEW.md                  # 冻结版硬件引脚、电气铁律与协议规范
└── tests/test_protocol.c                  # 固定测试向量单元测试
```

详细硬件引脚表与协议定义见 [docs/SPEC_OVERVIEW.md](docs/SPEC_OVERVIEW.md)。

按[首板 PC 清单](docs/PC_BENCH.md)区分空片首刷、日常 UF2 更新及两种 USB 速率。默认应用对应 23 键 HID，另有独立的 [XInput 应用](docs/PC_XINPUT.md)。[按键表](docs/BUTTONS.md)与 nRF 仓直接比对。
