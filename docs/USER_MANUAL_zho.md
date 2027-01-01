# EH3D-NODE-BUNGARD: 用户手册

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · **中文** · [Português](USER_MANUAL_por.md)

**[接线与烧录指南](WIRING_AND_FLASHING_zho.md)**

用于 ESP32-S3 的固件，替代电脑接到 Bungard CCD 钻铣机控制单元的 RS-232 口。程序用令牌通过 TCP 连接、使机器就绪并发送运动字节；节点排队后按线路速率发送（38400 波特 8N1）。它还读取机器指示灯、驱动主轴并提供网页面板。它不规划运动，也不保存自己的任务。

现状：规则已在电脑上测试，镜像可以编译。**从未写入或在电路板上运行，也未连接过机器。**

## 接线

**下列引脚和连接均为代码中定义的值。没有任何一项在真实电路板上核对过：请视为未确认，并对照电路板原理图用万用表核实。**

节点是直通 DB9 线的 DTE 端（不是交叉线）。**ESP32 引脚为 3.3 V，RS-232 约为 ±12 V：绝不可直接相连。**请使用 3.3 V 供电的 MAX3232 电平转换器。控制单元内部把 7、8 脚短接；2、6 脚不接。

| DB9 | 信号 | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| 信号 | GPIO | 含义 |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | 轴位于限位开关上。 |
| ENABLE / TOOL | 8 / 38 | 机器激活；刀具灯（从未见其点亮）。 |
| Spindle PWM | 4 | 2000 Hz PWM 送到 PWM 转 0-10 V 模块。 |
| Run FWD / REV | 5 / 6 | 正转与反转，绝不同时接通。 |
| E-stop | — | S3 板默认无引脚，请在设置中指定。 |
| RS-485 TX/RX/DE | — | 仅用于 `spindle.drive = modbus`；S3 板默认无引脚。 |

- 每个指示灯经晶体管读取（10 k 接 NPN 基极，集电极接引脚）：灯亮时引脚为低。不要把光耦的发光二极管直接并在指示灯上。
- 切勿把引脚直接接到变频器输入：应经晶体管、光耦或继电器，并加电阻保证芯片复位期间为关闭。与转换模块和变频器共地。
- 急停按钮应有两组触点：一组不经任何单片机直接断开主轴运行与使能线（承载板目前只是设计图），另一组以常闭对地回路经保护输入接到节点。
- 电路板：`s3-eth`（Waveshare ESP32-S3-ETH，W5500 用 GPIO 9-14）、`s3-wifi`（ESP32-S3-WROOM-1 N16R8）。`p4-eth` 为实验性，引脚表不同，打开 `pinout.enabled` 之前机器输出保持关闭。

## 首次设置

1. 从发布版获取对应电路板（`s3-eth` 或 `s3-wifi`）的镜像，或用 ESP-IDF 5.5.5 自行编译。`-complete.bin` 通过线缆写到地址 0；`-app.bin` 供面板升级。目前还没有任何镜像写入过电路板。
2. 在“机器”页设置控制链路的访问令牌（8 到 64 个可打印字符）。没有令牌节点拒绝受控。
3. 没有用户的节点会开启 Wi-Fi 网络 `EH3D-SETUP-xxxxxx`。其密码就是设置码，只显示在 USB 控制台上（每 15 秒重复一次）。
4. 连接该网络，打开 `http://192.168.4.1/`，输入设置码并创建管理员。
5. 设置联网方式（网线或要加入的 Wi-Fi）和节点名称。

上电后 30 秒内按住 BOOT 键 8 秒会清除设置和用户。

## 网页面板

端口 80 为 HTTP，443 为 HTTPS，证书由节点自行生成（模式 `http`、`both`、`https`，默认 `both`）。支持八种语言。角色：管理员（全部）和查看者（只读）。错误密码会被减速，来自未允许网络（`admin_sources`）的请求会被拒绝。

| 页面 | 含义 |
|---|---|
| Status | 链路、队列、指示灯、输入线、主轴；对机器唯一的操作是**停止按钮**（任何已登录用户）。停止输入按下或主轴驱动器无响应时，本页面会发出警告。 |
| Machine | 四张卡片：链路、控制单元、指示灯、主轴。引脚、端口和队列在重启后生效。 |
| Network | 有线或 Wi-Fi、DHCP 或固定地址、主机名、接入点、备用网络。 |
| Users | 创建、修改、删除用户和角色；修改自己的密码（8 到 64 个字符）。 |
| Firmware | 两个固件分区；上传镜像、从 GitHub 发布版安装、切换或复制分区。 |
| Log | 节点日志。 |
| System | 重启、恢复出厂、定时重启、时区与 NTP、导出和导入设置（导出文件含密钥类信息，请妥善保管）。 |
| Help | 每个页面一个帮助主题。 |

**部分操作需要再次输入密码。** 仅凭已打开的会话不能：创建用户、修改任何密码（包括自己的）、将某人设为管理员、恢复节点出厂设置，也不能进行以下更改：停止输入（`estop.*`）、停止和重启时发送的内容（`stop.*`）、引脚及其接线（`pinout.enabled`、`uart.*`、`lamps.*`、`spindle.*`、`rs485.*`、除 `poll_ms` 外的 `vfd.*`）、链路的静默、收尾和令牌限制（`idle_ms`、`max_drain_s`、`max_bad_hellos`、`brake_*`）的更改，或开启 `link.allow_open`、`link.allow_plain_token`、`link.finish_on_loss`、`update.allow_unsigned_upload`。节点会要求当前登录者的密码，并由节点自己校验（请求正文中的 `password_again`；修改自己的密码时为 `current`）。错误密码与登录共用同一次数限制，密码从不保存或记录。导出设置（文件包含机密信息；`POST /api/v1/config/export`）、删除用户、修改访问令牌（`link.token`）以及修改网络设置（`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`）时同样需要密码。停止机器从不需要密码。其他设置和收回权限仍照常进行。开启 `update.server_enabled` 和修改 `update.server_key` 时也需要输入密码。

## 接口

控制链路：一个 TCP 连接，端口 5800，帧格式 `0xB5 | 类型 | 长度 | 数据 | CRC-16`。链路不加密；令牌用 HMAC 证明而从不发送，每帧带计数器封印。同一时间只允许一个程序。

| 帧 | 含义 |
|---|---|
| `0x0A HelloMac` | 登录：对 Challenge 随机数做 HMAC-SHA256。 |
| `0x0B Sealed` | 其后的每一帧，带计数器和标签。 |
| `0x02 Arm / 0x03 Disarm` | 允许或禁止运动；Disarm 清空队列。 |
| `0x05 Write` | 发给控制单元的字节，仅就绪时接受。 |
| `0x06 Abort` | 清空队列、关驱动和主轴、解除就绪。 |
| `0x07 Ping` | 保持就绪会话存活。 |
| `0x08 Spindle` | 转速与方向，可选择排在队尾。 |
| `0x09 StopOnHome` | 所选轴的 HOME 灯亮起时丢弃队列。 |
| `0x81-0x86` | Info、Status（每 200 ms）、Rx、Error、HomeSeen、Challenge。详见 PROTOCOL.md。 |

面板 API（需登录）。它从不移动机器；`machine/stop` 只用于停止。

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**EH3D-SERVER 发送的更新**（出厂时关闭）：`GET /api/v1/server-update` 和 `POST /api/v1/server-update/image`，无需登录。每个请求都带有用本节点密钥和一次性随机数生成的证明。镜像只有带发布版本签名、适用于本板且版本更新时才会安装，机器处于上电待命状态时会拒绝。在 `https` 模式下，这两个路由只通过 HTTPS 应答：请在 EH3D-SERVER 中以 `https` 方案登记节点，并确认其证书指纹。仅在计算机上测试过。

## 设置

在面板中编辑并存入闪存。键位于 `machine.` 之下。

| 键 | 默认值 | 含义 |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | 停止时在发送 `0xC0` 之前清空发送 FIFO（未在电路板上试验；需要密码；重启后生效）。 |
| `stop.safe_state_on_restart` | `off` | 节点启动时和重启前发送 `0xC0`（未在电路板上试验；需要密码；重启后生效）。 |
| `link.port` | `5800` | 控制链路 TCP 端口。 |
| `link.token` | — | 访问令牌，只写。 |
| `link.allow_open` | `off` | 允许无令牌控制（仅台架）。 |
| `link.allow_plain_token` | `off` | 也接受明文令牌。 |
| `link.idle_ms` | `3000` | 就绪会话静默超过此时间即停止。 |
| `link.hello_timeout_ms` | `5000` | 没有有效 Hello 的连接会被关闭。 |
| `link.max_bad_hellos` | `5` | 错误 Hello 次数上限（0 为不限）。 |
| `link.queue_bytes` | `262144` | 节点可缓存的字节数。 |
| `link.finish_on_loss` | `off` | 程序消失时做完队列中的任务而不是立即停。 |
| `link.max_drain_s` | `600` | 独自执行的最长时间（秒）。 |
| `uart.rs232_inverted` | `on` | 转换器使控制线反相。 |
| `lamps.active_low` | `on` | 灯亮时引脚为低。 |
| `spindle.max_rpm` | `24000` | 满信号对应转速；0 表示无主轴。 |
| `spindle.reverse_delay_ms` | `3000` | 换向前必须停转的时间。 |
| `spindle.dir_single` | `off` | 一根运行线加一根方向线。 |
| `spindle.drive` | `analog` | `analog` 或 `modbus`（帧未确认）。 |
| `estop.enabled` | `off` | 读取物理急停输入。 |
| `pinout.enabled` | `on (s3) / off (p4)` | 机器引脚总开关。 |
| `selfcheck.enabled` | `on` | 节点自检。 |
| `update.allow_unsigned_upload` | `off` | 接受未签名的上传镜像（仅台架）。 |
| `update.server_enabled` | `off` | 接受 EH3D-SERVER 发送的更新（开启时需要密码）。 |
| `update.server_key` | - | EH3D-SERVER 为本节点生成的密钥，64 个十六进制字符；只写。 |

## 安全与停机行为

- 有效登录前不接受任何内容，仅就绪时接受字节。
- 就绪会话静默或断开（3 秒）会清空队列、发送 `0xC0`（驱动关闭）并将主轴置 0，除非开启 `finish_on_loss`。
- 停止后，发送 FIFO 中已有的最多 128 字节（约 33 ms）仍会发出。开启 `stop.drop_tx_fifo`（或编译选项 `EH3D_STOP_DROPS_TX_FIFO`）时，这些字节会被丢弃。
- 启用 `estop.enabled` 后，按下或断线会停主轴、队列和驱动，松开前无法就绪。出厂关闭。
- 主轴仅在就绪时启动，受 `max_rpm` 限制，转动中绝不换向。不施加制动。
- 控制单元自带的主轴锁存在使用后每次停止时都会释放；重启后的节点不知道其状态（未在机器上确认）。
- 节点只能通过指示灯看到限位；回零依赖控制单元停住轴。
- **本设备不是安全系统。**保护人员的急停必须不依赖固件、自行切断机器。

## 错误代码

控制链路的错误帧（0x84）：

| 代码 | 含义 |
|---|---|
| 1 | 未登录。 |
| 2 | 令牌错误。 |
| 3 | 未就绪。 |
| 4 | 队列已满，请等待。 |
| 5 | 帧错误。 |
| 6 | 开放控制被拒绝。 |
| 7 | 空闲超时。 |
| 8 | 无主轴输出。 |
| 9 | 换向前先停主轴。 |
| 10 | 主轴停转时间不足，不能换向。 |
| 11 | 节点正在完成任务。 |
| 12 | 令牌以明文发送；请发送证明。 |
| 13 | 封印帧标签或计数器错误；连接关闭。 |
| 14 | 封印会话中出现明文帧。 |
| 15 | 急停已按下。 |
| 16 | 因错误令牌过多被锁定。 |
| 17 | 正在安装镜像。 |
| 18 | 有人按下了面板上的停止按钮：机器已停止并解除解锁。 |

自检代码（见 `selfcheck_codes`；结论为 `ok`、`warn` 或 `fail`）：

| 代码 | 级别 | 含义 |
|---|---|---|
| `BND-N01` | warn | 网络未连接。 |
| `BND-S01` | warn | 无令牌且开放控制关闭：拒绝控制。 |
| `BND-S02` | warn | 开放控制已开：网络上任何人都能操作。 |
| `BND-S03` | info | 程序离开后会做完任务。 |
| `BND-S04` | warn | 空闲时间超过上限。 |
| `BND-Q01` | warn | 队列快满。 |
| `BND-P01` | fail | 主轴超过最高转速。 |
| `BND-P02` | info | 无主轴输出。 |
| `BND-D01` | info | 正在完成现有任务。 |
| `BND-C01` | info | 机器引脚关闭。 |
| `BND-C02` | warn | RS-485 变频器帧未确认。 |
| `BND-C03` | fail | 变频器无应答：无法确认主轴已停。 |
| `BND-E01` | warn | 引脚已开但物理急停输入关闭。 |
| `BND-U01` | warn | 接受无签名的上传(台架设置)。 |

网页面板的拒绝原因：

| 代码 | 含义 |
|---|---|
| `403 outside_network` | 请求来自未允许的网络。 |
| `403 forbidden` | 当前角色无权执行。 |
| `429 too_many_attempts` | 错误密码过多；请等待 `wait_s` 秒。 |
| `403 password_again` | 此操作需要再次输入密码。 |
| `403 wrong_password` | 再次输入的密码错误。 |
| `invalid` | 某项设置有误；`problems` 列出各字段。 |
| `422 would_lock_out` | 新的允许网络列表会把你自己挡在外面。 |
| `409 not_newer` | 镜像版本不比当前运行的新。 |
| `wrong_firmware` | 镜像属于其他电路板，或未标明电路板（旧镜像）。 |
| `409 machine_armed` | 有程序正使机器处于就绪状态：不保存设置，重启推迟。 |

## 故障排除

| 现象 | 检查或处理 |
|---|---|
| 不知道设置码。 | 查看 USB 控制台，每 15 秒打印一次。 |
| 连不上节点。 | 90 秒拿不到地址会重新开启设置网络。检查网线或 Wi-Fi。 |
| 程序被拒绝。 | 是否设了令牌？是否有别的程序在连接？查看错误代码。 |
| 设置无法保存。 | 先让程序解除就绪（409 `machine_armed`）。 |
| 控制单元不理会节点。 | 检查转换器、DTR 与 DCD、`rs232_inverted` 以及是否为直通线。空闲时 DB9 上的 TXD 应为负电压。 |
| 主轴不转。 | 已就绪吗？`max_rpm` 大于 0 吗？检查转换器供电、共地、变频器外部控制。 |
| 新镜像自动回退。 | 只有面板启动且网络可达才会确认，否则引导程序回退。 |

## 限制

- 一台机器、一个主轴、一次一个程序。
- 链路和 HTTP 面板只适合可信的车间网络，不可暴露到互联网。
- 限位只能通过指示灯看到。
- Huanyang HY02D223B 的 RS-485 帧来自公开资料，未经确认。
- 面板上传会校验签名和版本；手动设错变频器频率可能损坏 400 Hz 主轴。
- ESP32-P4 没有 Wi-Fi。

## 未在硬件上验证

一切需要硬件的部分：

- 在电路板上刷写、首次设置和网页面板。
- 与真实控制单元的链路及任何轴运动。
- 指示灯、主轴（模拟或 RS-485）、急停输入、断线后做完任务。
- 从 GitHub 升级、回退以及 `p4-eth` 镜像。

首次运动前请按 HARDWARE_CHECKLIST.md 执行，取下刀具，手靠近电源开关。
