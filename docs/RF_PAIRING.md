# SW3 配对手势

J1 供电时按住 SW3 满三秒，通过 PB1/SYNC_SOF 发送单个 20 ms 配对命令脉冲。在该脉冲内暂停普通 SOF 脉冲，USB 端点仍正常工作。短按松开切换模式。上电时按住仍可强制 FS。J2 供电继续受模式和 PA9 互锁控制。配对期间无线桥暂停游戏接收，AT32 超时回中。[配对操作和掉电恢复](https://github.com/SkyWithClouds/wireless-hitbox-nrf52840/blob/main/docs/PAIRING.md)
