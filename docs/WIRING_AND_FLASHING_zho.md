# EH3D-NODE-BUNGARD: 接线与烧录指南

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · **中文** · [Português](WIRING_AND_FLASHING_por.md)

[用户手册](USER_MANUAL_zho.md)

> **这里描述的内容从未在任何电路板、模组或机器上试过。** 所有信息都来自源代码、其配置和已发布的文件。请用你的电路板原理图和万用表核对每个引脚，取下刀具，并把手放在电源总开关旁。以上任何内容都不是安全系统。

*本译文未经母语者审校，以英文页面为准。*

本节点在 Bungard CCD 机器控制单元的 RS-232 口上替代电脑。完整接线说明见 [WIRING.md](WIRING.md)。

## 1. 所需物品

- 一块 ESP32-S3 板：**s3-eth**（Waveshare ESP32-S3-ETH，W5500，有线）或 **s3-wifi**（ESP32-S3-WROOM-1 N16R8，仅 Wi-Fi）。16 MB flash，八线 PSRAM。每个镜像只适用于一种板。
- 一根 USB 数据线和一台装有 Python 的电脑。
- 一个 3.3 V 供电的 MAX3232 RS-232 转换器和一根直通 DB9 线（不是交叉线）。
- 指示灯需要五个 NPN 晶体管；主轴需要 PWM 转 0-10 V 模块和两个继电器或光耦。

## 2. 电路板与供电

通过 USB-C 或 5 V 引脚供电；带 PoE 部件的以太网板也可用 PoE。切勿同时使用 PoE 和 5 V。

代码中有 `p4-eth`（ESP32-P4）配置，属实验性质，未发布镜像。[BOARD.md](BOARD.md) 中的载板只是纸面设计。

## 3. 接线：输入与输出

节点是线缆的 DTE 端。**ESP32 引脚为 3.3 V，RS-232 约为 ±12 V：绝不可直接相连。** 下表是 S3 板的出厂引脚，全部可在面板（机器页面）中修改。

| DB9 引脚 | 信号 | GPIO | 经 MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| 信号 | GPIO | 方向 |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | 输入 |
| ENABLE / TOOL | 8 / 38 | 输入 |
| 主轴转速 PWM | 4 | 输出 |
| FWD / REV | 5 / 6 | 输出 |

- DB9 的 7、8 脚在控制单元内部短接；2、6 脚不使用。
- 指示灯：灯的阳极 → 10 kΩ → NPN 基极，发射极接地，集电极接引脚。灯亮时引脚为低电平。不要把光耦的 LED 直接并在指示灯上。
- 主轴：PWM（2000 Hz）接 0-10 V 转换模块，其输出接变频器的 VI 和 ACM。FWD、REV 通过继电器或光耦把 FOR、REV 与 DCM 接通，绝不直连；各加一个 10 kΩ 电阻，使芯片启动期间保持断开。
- 节点、转换模块和机器共地。没有主轴时把 `spindle.max_rpm` 设为 0。
- 首次启动前，把 [WIRING.md](WIRING.md) 中的变频器参数与其手册核对：频率错误会损坏主轴。

## 4. 物理急停

**停止输入出厂时是关闭的**（`machine.estop.enabled` 关闭，S3 板未选引脚）。启用前节点不读取任何按钮，且在机器引脚启用时自检会报告 `BND-E01`。启用方法：

1. 在一个空闲 GPIO 与地之间接一个**常闭（NC）**触点，经光耦或带保护的输入。
2. 在面板的机器页面启用急停，选择引脚，保持“低电平有效”关闭。
3. 保存并重启。按下或断线即停止。松开按钮后由程序重新解锁。

- 若为常开（NO）触点，开启 `estop.active_low`；此时**无法**检测断线。
- 对地短路无法检测。
- 按钮还必须用第二对触点、不经任何单片机，**自行**切断变频器和控制单元。节点的输入绝不能是唯一的急停。

## 5. 烧录固件

以下命令使用 `s3-eth` 文件。Wi-Fi 板请把 `s3-eth` 换成 `s3-wifi`。

从[最新版本](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest)下载 `eh3d-node-bungard-0.1.6-s3-eth-complete.bin` 和 `eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256` 到同一文件夹（撰写时为 0.1.6，请使用最新的文件名）。

在 PowerShell 中校验下载。两个值必须一致，否则不要使用该文件。

```powershell
(Get-FileHash .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256
```

安装 esptool，用 USB 数据线连接电路板，在设备管理器中找到端口（`COM5` 仅为示例）。如果端口未出现，按住 BOOT，按一下 RESET，再松开 BOOT。写入前 `flash_id` 必须有响应。

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.1.6-s3-eth-complete.bin
```

`-complete.bin` 写入地址 `0x0`，**会覆盖已保存的设置和用户**。`-app.bin` 仅用于节点运行后在面板的固件页面升级。

`.sig` 文件是固件在自身升级时校验的签名；用数据线烧录不会校验它们，因此请核对 SHA-256。

### 没有电路板标记的镜像，以及用数据线恢复

从 0.2.0 之后的版本起，节点会拒绝所有未标明电路板的固件镜像（`wrong_firmware`）：从面板发送的文件、GitHub 发布版本、EH3D-SERVER 发送的镜像，以及启动另一个分区。**已经发布的镜像（0.2.0 及之前）没有标记，会被拒绝**，因此装有新固件的节点无法从面板退回到它们。仍在运行旧固件的节点可以照常更新到新固件。

要换回旧镜像，或恢复无法通过网络更新的节点，请使用数据线：用上面的命令（`write_flash 0x0`）写入对应电路板的 `-complete.bin`。数据线方式不检查标记。它会覆盖已保存的设置和用户，如果节点还能响应，请先导出设置。尚未在实际电路板上试过。

## 6. 首次启动

日志和设置码从芯片的**原生 USB 口**（GPIO 19/20）输出，115200 波特，任意串口监视器即可。有两个 USB 插座的板请使用原生口，而不是 USB 转串口那个。

1. 打开串口监视器并复位电路板。在没有用户之前，设置码每 15 秒打印一次。
2. 连接 Wi-Fi 网络 `EH3D-SETUP-xxxxxx`，密码就是该设置码。
3. 打开 `http://192.168.4.1/`，输入设置码并创建管理员。
4. 选择接入方式（网线或要加入的 Wi-Fi）和节点名称。
5. 在机器页面设置控制链路的访问令牌（8 到 64 个可打印字符）。没有令牌节点拒绝受控。

上电后 30 秒内按住 BOOT 8 秒会清除设置和用户。

## 7. 如何检查

- 串口日志显示 `EH3D-NODE-BUNGARD` 和版本号；面板固件页面显示相同版本。
- 接机器之前：DB9 上 TXD 空闲时必须为负电压。
- 状态页面：各轴压到限位时 HOME 指示灯变化。
- 启用急停后：按下按钮，再拔掉它的一根线；两种情况都必须显示停止并拒绝解锁。
- 在电脑上、仓库副本中运行只读自检：

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

加上 `--active` 会转动主轴并测量停止时间：仅在取下刀具时进行。按 [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) 操作；任一停止步骤失败就不要运行任务。

## 8. 尚不清楚的内容

- 欧式插卡控制单元及其接口卡的完整引脚定义（上述 DB9 信号和指示灯阳极之外）。
- Huanyang HY02D223B 变频器的 RS-485 帧：根据公开资料编写，未经确认。请保持 `spindle.drive = analog`。
- 这些引脚在你的板子排针上是否空闲，以及机箱 5 V 电源能提供多少电流。
