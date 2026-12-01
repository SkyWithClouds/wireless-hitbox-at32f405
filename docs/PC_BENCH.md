# PCB4_1 首板 PC 验收

1. 断开 J2。在 J4 用支持 AT32F405CCT7 的 SWD 编程器写入 first-flash 包内的 cherryuf2_pcb41.hex，按 HEX 自带地址写入并做读回校验。也可按住 SW2、复位并松开后在 J1 检查厂商 ROM DFU 枚举；确认型号、接口和内部 Flash 基址后用雅特力 ISP 写入同一 bootloader 至 0x08000000。记录实际 ROM 枚举信息。不要用 USB-A 对 USB-A 线接 PC。
2. 释放 BOOT0，连接 J1 并双击 SW1。检查 INFO_UF2.TXT 的 PCB4_1 标识，拖入 v2_rx_at32f405_8k.uf2。SuperMini 小口双击 SW4，确认 S140 v6 / 0x26000 后拖入 nRF 桥的 UF2。
3. 限流供电并依次测仅小口、仅 J1、双口及拔除 J1。仅小口时 PA9 低、PA8 低、J2 无 5 V，J1 不挂接；J1 上电 PA9 约 2.5 V。PC 模式 J2 始终断电。检查复位、UF2 传输和模式切换期间的波形。
4. 默认接 PC，使用 USBTreeView 或 lsusb -t / lsusb -v 查 480 Mbit/s 和 interrupt IN bInterval=1。用连续 IN 请求和支持高速的 USB 分析仪统计 1 s 内的微帧、DATA/NAK 和 PB1 脉冲。应用层手柄事件经常合并相同报告。分开记录端点轮询与有效报告间隔。
5. 主机模式仍接同一 PC。按 SW3，观察断开、重新枚举为 12 Mbit/s，端点间隔 1 ms。此时才应看到 PA8 高和 J2 供电；再按一次应返回 HS 并切断 J2。用 PC 作上游、已知 USB 外设作下游记录描述符、F0–F3 Feature 事务、拔插恢复及 J1 枚举连续性。J2 限流约 340 mA，记录负载峰值。PS4、PS5、Xbox 互通均未作游戏机验收。
6. 用匹配 RF 空口格式的测试发射机发单键、赛事锁、对向键、重复序号、255→0、CRC 错帧和断链。测 RF_IRQ→CS、96 个时钟、6.75 MHz 模式 0 读帧、HID bit 0..22 和 150 ms 断链释放。与 J1 的 USB 分析仪记录对时。频点和驻留行为见 nRF 仓 docs/RX_FLASH.md。

## 设备配置

PC 默认是 23-button HID Gamepad。主机模式固定枚举为 FS 分类街机 HID，在 SOF 直接采本地按键。J2 只转发接入实体设备的认证 Feature 请求。拔出 J2 后 J1 保持枚举和本地报告，重新插入后从新认证会话开始。[报告和测试范围](PS_ARCADE.md)
