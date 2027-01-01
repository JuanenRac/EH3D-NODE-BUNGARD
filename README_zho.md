<!-- =============================================================================
EH3D-NODE-BUNGARD
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/EH3D_BANNER.svg" alt="EH3D-NODE-BUNGARD banner" width="100%">
</p>

# 📡 EH3D-NODE-BUNGARD

<p align="center"><a href="README.md">🇺🇸 English</a> | <a href="README_spa.md">🇪🇸 Español</a> | <a href="README_fra.md">🇫🇷 Français</a> | <a href="README_ita.md">🇮🇹 Italiano</a> | <a href="README_deu.md">🇩🇪 Deutsch</a> | 🇨🇳 <b>中文</b> | <a href="README_jpn.md">🇯🇵 日本語</a> | <a href="README_por.md">🇵🇹 Português</a></p>

### 一个 ESP32-S3 节点，安装在 Bungard CCD 机器的机箱里，接到其控制单元的 RS-232 端口，让 EH3D 程序通过以太网或 Wi-Fi 驱动机器，机器的指示灯和主轴驱动器在同一块板上

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17%20%2B%20ESP--IDF-00599C.svg" alt="C++17 and ESP-IDF">
  <img src="https://img.shields.io/badge/Languages-8-00E5FF.svg" alt="Languages">
  <img src="https://img.shields.io/badge/Version-0.2.3-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-4CAF50.svg" alt="Maturity">
</p>

---

**诚实性核对 - 今天真正能运行的内容：** ESP32-S3（ESP-IDF 5.5）的 C++17 固件，把 Bungard CCD 机器控制单元的 RS-232 端口变成网络端口：程序用访问令牌通过 TCP 连接、给机器上膛并发送运动的字节，节点把它们排队，并以线路自身的节奏送到线上。它还读取机器的指示灯（HOME X、Y、Z，ENABLE，TOOL），通过 0-10 V 速度信号和运行/方向线驱动主轴，并带有侧边菜单的网页面板（8 种语言），用于设置、用户、网络、更新和机器自身的设置。链路规则和设置已在计算机上测试（14 个测试程序，统计到 29,367 项检查），固件在两种板子上都无警告地编译。**尚未烧录或在电路板上运行**，也没有接到任何机器上，而把 RS-232 转换器、指示灯输入和主轴驱动器集合起来的载板只是纸面上的设计。

---

> **安全（safety）与信息安全现状：** 这不是安全系统（safety）。接线错误的节点或设置错误的主轴驱动器，都可能使机器运动或使刀具旋转。节点没有访问令牌就拒绝被控制，只在程序已让它上膛期间接收给机器的字节，并在会话沉默或连接断开时停止（清空队列，关闭步进驱动器和主轴；除非开启了让它完成所持作业的可选设置）。它只能通过指示灯看到机器的限位开关，它的急停输入出厂时为关闭状态：只有开启并接线后才起作用（载板上留有按钮的位置），从未在电路板上试过，也不能代替切断电源的停止装置。主轴驱动器接市电：请按厂家手册接线和设置。面板绝不会移动机器，并且在程序让机器处于上膛状态时拒绝保存设置。该项目是独立的：不由 Bungard Elektronik 制造、认可或支持，出现产品名称只是为了说明它打算配合哪些机器和驱动器使用。

## 📋 速览

| | |
|---|---|
| 版本 | `0.2.3` |
| 成熟度 | 可用 |
| 测试 | 14 个主机测试程序（统计到 29,367 项检查） |
| 技术栈 | C++17, ESP-IDF 5.5, ESP32-S3 |
| 真实硬件 | 否：两个固件镜像都能编译，但没有烧录或在电路板上运行过，也没有接到机器上 |

**跳转到：** [概述](#-概述) · [架构](#-架构) · [快速开始](#-快速开始) · [测试](#-测试) · [结构](#-仓库结构) · [相关项目](#-相关项目)

## 🚦 项目状态

每一行是本仓库的一个部分，灯号表示它今天做到了哪一步。内容依据仓库能够展示的证据（测试、构建、运行），而不是计划。

🟢 已完成并验证 · 🟡 可用，有已知限制 · 🟠 部分完成或尚未验证 · 🔴 未完成或不可用

| 领域 | 状态 | 在这里的含义 |
|---|---|---|
| 软件 | 🟡 | ESP32-S3（ESP-IDF 5.5，C++17）的固件在以太网和 Wi-Fi 两种板子上都无警告地编译；还没有烧录任何镜像。 |
| 测试 | 🟡 | 14 个主机测试程序通过（`ctest`）：针对链路、设置、机器规则和共享基础的 29,367 项检查，另有面板文本（8 种语言共 450 行）和任务栈（13 个任务）的检查。 |
| 控制链路 | 🟡 | 帧协议（CRC、令牌登录、上膛、字节队列、会话沉默时停止）由主机测试覆盖；还没有程序与真实节点通信过。 |
| 网页面板 | 🟡 | 网页面板（侧边菜单，8 种语言：设置、机器、网络、用户、更新、日志、系统）的文本已检查，并在浏览器中对节点的模拟进行过测试；从未从电路板上提供过服务。 |
| 主轴与指示灯 | 🟠 | 0-10 V 速度信号、运行和方向线（旋转时不允许反转）以及五路指示灯输入已在主机上测试；没有连接过主轴驱动器或机器。 |
| 更新 | 🟠 | 上传到两个固件槽之一并带回滚和确认的流程已在主机上测试；更新从未在电路板上运行。 |
| 安全 | 🟡 | USB 控制台上的设置码、访问令牌、用户和角色、可选的 HTTPS，且没有把机密编译进去；链路断开时会自行停止。急停输入出厂时关闭，且未在电路板上试过；也未经独立审查。 |
| 真实硬件 | 🔴 | 没有电路板运行过这个固件，带有 RS-232 转换器、指示灯输入和主轴驱动器的载板只是纸面上的设计。 |
| 文档 | 🟡 | 八种语言的 README、协议、固件、接线和载板设计。 |

## 🎯 概述

* **控制链路**（TCP，默认端口 5800）：带 CRC 的帧协议、使用访问令牌登录、上膛、给控制单元的字节队列，以及会话沉默或断开时停止。程序发送已按间隔排好的运动字节，节点的 UART 把它们准确地放到线上，这是 USB 串口适配器在高速下做不到的。
* **通往控制单元的串行线路**：通过 MAX3232 的 38400 波特 8N1，带握手用的 DTR、DCD 和 RI 线。引脚以及收发器是否反相线路都是设置项。
* **指示灯**：HOME X、HOME Y、HOME Z、ENABLE 和 TOOL 通过缓冲晶体管读取，显示在状态和面板中，一个请求可以让节点在某个轴回到原点的瞬间丢弃搜索的剩余部分，因此程序不必再在数据流中间读取原点线。
* **主轴**：用于 0-10 V 转换器的速度 PWM（默认满信号对应 24000 rpm，面向 Huanyang HY02D223B 之类的变频器）和正转/反转线，旋转时或刚停止后不会换向，机器一停止它就停止。
* **各处的停止都一样：** 停止机器的每种方式（Abort、Disarm、链路静默、回零停止、面板的停止）都会命令硬件关闭主轴，不管会话自己以为是什么状态，因此停止从不依赖状态副本是否正确。一个带主轴模型的测试（队列中的命令在其之前的字节发出后启动主轴，清空会丢掉尚未发出的内容）和数千个随机序列，检查任何停止之后主轴都是关闭的，且队列中剩下的内容无法再启动它。
* **会自我判断的节点：** `GET /api/v1/machine/status` 带有一个结论（`selfcheck`：ok、warn、fail）和给出原因的代码（`selfcheck_codes`：网络未连通、没有令牌、开放控制已开启、空闲时间过长、队列几乎已满、主轴超过最高转速等）。阈值是 `machine.selfcheck` 设置，无需重启即可生效；代码列在 [docs/SELF_CHECK.md](docs/SELF_CHECK.md)，并有测试保证该页面与固件一致。已在电脑上用硬件替身测试；未在电路板上运行。
* **面板**（HTTP 和 HTTPS，8 种语言，宽屏时菜单在左侧，手机上在顶部）：用 USB 控制台显示的代码进行首次设置、用户、以太网或 Wi-Fi、控制链路、RS-232 引脚、指示灯和主轴、日志，以及上传到两个固件槽之一并可回滚的更新。镜像中没有编译进任何机密。
* **自我保护**：监视任务和内存的看门狗，内存不足时面板入口处的闸门，以及节点可被访问后对新镜像的确认。
* **板子**：Waveshare ESP32-S3-ETH（W5500 以太网）和 ESP32-S3-WROOM-1 N16R8（Wi-Fi），各有一个镜像。载板（100 x 100 mm）的设计在 `docs/BOARD.md` 中。
* **机器**：带 DOS 软件 4.6 串口控制单元的 Bungard CCD MTC 和 CCD/2 MTC。两个 ATC 型号不在范围内；XL 型号及之后的机器有自己的现代控制单元。
* **自主完成**（默认关闭，一个设置）：程序或服务器消失时，节点把队列中已有的字节（包括排队的主轴命令）执行到结束，然后关闭主轴和驱动器。队列存放在外部 RAM 中（最多 4 MB，可达数分钟的运动），时间限制、Abort 和面板的停止按钮都会终止它。节点还有一个用于物理停止按钮的输入（出厂时关闭，尚未在电路板上试验）。

## 🧩 在 EH3D 中的角色

EH3D-NODE-BUNGARD 是 EH3D 程序与机器之间的最后一级：目前 EH3D-DRILLPRO 和 EH3D-ROUTEPRO 直接连接它，EH3D-SERVER 则在前面为其他客户端服务。它是 EH3D 家族的第一个节点，其设置、面板和更新机制将与后续节点共享（公共基础位于 EH3D-COMMON）。

## 🏛️ 架构

<p align="center">
  <img src="images/architecture.svg" alt="EH3D-NODE-BUNGARD 的架构：谁在使用、包含什么、依赖什么" width="100%">
</p>

本仓库各部分如何协作：谁在使用它、它包含什么、它依赖什么。图片由 `docs/architecture.json` 绘制，并与代码核对。

## 🖼️ 屏幕截图

<p align="center">
  <img src="images/screenshots/panel-overview.png" alt="panel-overview" width="100%">
</p>

<p align="center"><em>“概览”页面：节点、硬件、时钟、带两个固件槽的闪存和网络。</em></p>

<p align="center">
  <img src="images/screenshots/panel-status.png" alt="panel-status" width="100%">
</p>

<p align="center"><em>“状态”页面，使用与其他 EH3D 程序相同的 Forge 主题。</em></p>

<p align="center">
  <img src="images/screenshots/panel-machine.png" alt="panel-machine" width="100%">
</p>

<p align="center"><em>“机器”页面：控制链路、RS-232 引脚、指示灯、主轴和访问令牌。</em></p>

<p align="center">
  <img src="images/screenshots/panel-wifi.png" alt="panel-wifi" width="100%">
</p>

<p align="center"><em>“Wi-Fi”页面：节点加入的网络，以及断开时使用的最多三个备用网络。</em></p>

<p align="center">
  <img src="images/screenshots/panel-update.png" alt="panel-update" width="100%">
</p>

<p align="center"><em>“固件”页面：从 GitHub 更新、上传文件，以及两个槽及其相互复制。</em></p>

<p align="center">
  <img src="images/screenshots/panel-help.png" alt="panel-help" width="100%">
</p>

<p align="center"><em>“帮助”页面：面板每个页面各有一个主题。</em></p>

## ✨ 功能

* **带侧边菜单的面板：** 七个页面（状态、机器、网络、用户、固件、日志、系统），宽屏时菜单在左侧，手机上在顶部，语言、主题和退出登录在旁边。
* **一个镜像，没有机密：** 节点之间不同的一切都是在面板中编辑的、存于闪存的一份设置文档；没有密码、令牌或网络被编译进去。
* **时序正确的字节：** 程序安排每一步，节点的 UART 以线路自身的节奏发送字节，这是 USB 适配器保持不了的。
* **实时看到回原点：** 读取五路指示灯，一个请求可在某个轴回到原点的瞬间丢弃搜索的剩余部分。
* **带护栏的主轴：** 转速限制在节点设计的最高转速以内，旋转时或刚停止后不允许反转，随机器一起停止。
* **可回滚的更新：** 镜像写入未运行的槽，在节点可被访问前处于试用状态；无法访问时引导程序会回退。
* **来自 EH3D-SERVER 的更新：** 出厂时关闭；有了节点密钥，服务器可以发送适用于本板、带签名且更新的镜像，机器处于上电待命状态时绝不接受（仅在计算机上测试过）。
* **自我照看：** 看门狗监视任务和内存，九十秒后仍没有地址的节点会重新打开设置网络，避免一直无法访问。
* **节点面板与 A.R.M.O.R. 的节点一致：** 分组菜单（节点、网络、系统），底部有语言选择和退出登录；概览页（节点、硬件、时钟、闪存和网络）、最多三个备用网络的 Wi-Fi 页（主网络丢失时节点会尝试它们）、完整的帮助页和关于页；固件页提供来自 GitHub 的更新（查找项目的最新发布，检查其 SHA-256 并安装到另一个槽位）、两个槽位之间的切换，以及把正在运行的固件复制到另一个槽位。
* **8 种语言：** 节点的网页面板支持英语、西班牙语、意大利语、德语、法语、葡萄牙语（葡萄牙）、中文和日语。代码 `pt-br` 和 `fr-ca` 按葡萄牙语和法语读取；其他语言的代码一律视为未知，面板显示英语。
* **始终可见的保存栏与设置备份：** “保存”和“保存并重启”始终出现在有设置的页面上（没有更改时为灰色并附说明），管理员随时可用“重启”；“系统”页面可把全部设置导出为文件（含 Wi-Fi 密码和令牌：请私密保存），并可导回表单而不发送任何内容，因此每个页面用各自的“保存”来保存；节点的 ID、名称和主机名绝不会被导入更改。“网络”页面还可编辑名称、时间服务器、时区和定期重启，备用 Wi-Fi 网络现在也算作更改，并在保存时发送。为浏览器编写；尚未在电路板上试过。

## 🔒 安全与防护

| 威胁 | 防御 |
|---|---|
| 网络上有人驱动机器 | 在访问令牌（8 到 64 个可打印字符）正确之前，链路拒绝除 Hello 外的一切；没有令牌的节点拒绝控制，除非开启了调试用设置 `allow_open`（默认关闭）；一次只允许一个程序 |
| 意外移动机器的程序 | 只在上膛时接收字节，且仅当整帧能放进队列；主轴命令会被限制在最高转速以内，若会使正在旋转的主轴反转则被拒绝 |
| 脱落的电缆，或在运动中途死掉的程序 | 上膛的会话沉默超过 `idle_ms`（默认 3000 ms）或连接断开时，会清空队列并发送驱动器关闭字节 `0xC0`；主轴降到 0 rpm；如果发出的字节置位了控制单元自带主轴的运行位，随后会将其清除（未在实机上确认） |
| 有人访问面板 | 第一个管理员用只出现在 USB 控制台上的设置码创建；两种角色（管理员、查看者）；错误密码会被减速，持续失败的来源地址会被封锁一段时间；HTTP、HTTPS 或两者 |
| 固件或仓库中的机密 | 没有机密被编译进去：令牌、网络和引脚都是闪存中的设置；令牌在面板和 API 中只可写 |
| 会打断运动的设置写入 | 当程序让机器处于上膛状态时，面板拒绝保存设置（HTTP 409 `machine_armed`），并推迟重启 |
| 错误的引脚分配 | 板子保留的引脚（闪存、PSRAM、USB、以太网芯片）会被拒绝，且任何引脚不得承担两个用途 |
| 有问题的固件镜像 | 其他项目的镜像或空槽会被拒绝；新镜像处于试用状态，如果面板无法启动或五分钟内无法访问节点，引导程序会回到之前的镜像 |
| 内存耗尽或死机的节点 | 看门狗监视任务和内部内存，重启而不形成循环；内存不足时面板入口处有闸门 |
| 有人拿到了节点 | 上电后前三十秒内按住 BOOT 八秒会清除设置和用户（物理接触就是复位，这是设计如此） |

**没有防御的内容：** 急停输入在开启并接线之前处于关闭状态，且未在电路板上试过；节点只能通过指示灯看到限位开关；固件只有带 EH3D 发布密钥的签名才会安装（面板上传、GitHub 和 EH3D-SERVER），除非出厂时关闭的台架设置 `update.allow_unsigned_upload` 允许上传未签名的文件；控制链路未加密（令牌只被证明、从不发送，每条指令都带计数器封印）；HTTPS 面板自行生成的证书会让浏览器报警；没有任何东西在电路板上运行过，也未经独立审查。请私下报告漏洞（见 [SECURITY.md](SECURITY.md)）。

## 🔌 接口

| 接口 | 内容 | 位置 |
|---|---|---|
| 控制链路 | TCP，默认端口 5800：帧 `0xB5, 类型, 长度, 载荷, CRC-16`，带令牌的 Hello、Arm、Write、Abort、Ping、StopOnHome、Spindle；节点回复 Info、Status（每 200 ms）、Rx、HomeSeen 和 Error | [docs/PROTOCOL.md](docs/PROTOCOL.md)、`core/frame.hpp`、`main/link_server.cpp` |
| 网页面板 | 端口 80 上的 HTTP 和端口 443 上的 HTTPS（模式是设置项），8 种语言，`/api/v1/` 下的 API（`GET`/`PUT /api/v1/machine`、`GET /api/v1/machine/status` 和基础的共享路由） | [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md)、`main/web_server.cpp`、`panel/` |
| 通往控制单元的 RS-232 | 通过 MAX3232 的 38400 波特 8N1 UART，DTR（输出）、DCD 和 RI（输入） | [docs/WIRING.md](docs/WIRING.md)、`main/central_uart.cpp` |
| 指示灯 | HOME X、HOME Y、HOME Z、ENABLE 和 TOOL，经缓冲晶体管的五路输入 | [docs/WIRING.md](docs/WIRING.md)、`main/lamps.cpp` |
| 主轴 | 用于 0-10 V 转换器的速度 PWM 和正转/反转线 | [docs/BOARD.md](docs/BOARD.md)、`main/spindle.cpp` |
| USB 控制台 | 显示设置码，并通过串口接受 Improv Wi-Fi | `main/improv_serial.cpp` |
| 设置网络 | 节点在没有用户时会打开 Wi-Fi `EH3D-SETUP-xxxxxx` | [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md) |

## ⚙️ 配置

一切都是闪存中的设置，在面板（机器页）中编辑，所以同一个镜像适用于每个节点。下面是从未配置过的节点的数值；超出范围的值在保存时会被拒绝。

| 设置 | 默认值 | 范围 | 作用 |
|---|---|---|---|
| `machine.link.port` | 5800 | 1024 到 65535 | 控制链路的 TCP 端口 |
| `machine.link.token` | 无 | 8 到 64 个可打印字符；只可写 | 访问令牌；没有它节点就拒绝被控制 |
| `machine.link.allow_open` | 关 | 开或关 | 调试用设置：不要令牌也接受控制 |
| `machine.link.idle_ms` | 3000 | 200 到 60000 | 上膛的会话可沉默多久，超过则节点停止 |
| `machine.link.queue_bytes` | 262144 | 1024 到 4194304 | 给控制单元的字节队列，位于外部 RAM |
| `machine.link.finish_on_loss` | 关 | 开或关 | 程序消失时完成队列中已有的作业 |
| `machine.link.max_drain_s` | 600 | 10 到 3600 | 这种情况下节点可独自继续的最长秒数 |
| `machine.uart.*` | tx 17、rx 18、dtr 15、dcd 16、ri 21，cts 和 dsr 未接线；收发器反相 | 板上的空闲引脚，可选项为 -1 | 串行线路的引脚 |
| `machine.lamps.*` | HOME X 1、Y 2、Z 7、ENABLE 8、TOOL 38；低电平有效 | 空闲引脚 | 五路指示灯输入 |
| `machine.spindle.max_rpm` | 24000 | 0 到 65535（0：无主轴输出） | 满信号时的转速 |
| `machine.spindle.pwm_hz` | 2000 | 100 到 40000 | 速度信号的频率 |
| `machine.spindle.reverse_delay_ms` | 3000 | 0 到 60000 | 主轴需停止多久后才可反向旋转 |
| `web.mode` | `both` | `http`、`both` 或 `https` | 面板在 80 端口、443 端口还是两者上提供 |

主轴的引脚（PWM 4、正转 5、反转 6）也是设置项。每个节点都有的设置（名称、接入方式、接入点、地址、时钟、语言、定期重启）在基础中，并在 [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md) 中说明。

## 🚀 快速开始

主机测试需要 C++17 编译器和 CMake，固件需要 ESP-IDF 5.5（或 Docker）。

```bash
build.bat            # the host tests (Windows)  -  ./build.sh on Linux
tools/build_node.sh s3-eth      # or s3-wifi, or p4-eth (experimental): the firmware, in the ESP-IDF container
python -I tools/ci_validate.py
```

`tools/build_node.sh s3-eth`（或 `s3-wifi`）在 ESP-IDF 容器中编译镜像；在 Windows 上，已安装的 ESP-IDF 5.5.5 也能做同样的事。镜像 `dist/eh3d-node-bungard-<版本>-<板子>-complete.bin` 只适用于一种板子：用 `python -m esptool --chip esp32s3 -p COMx write_flash 0x0 <镜像>` 把它烧录到地址 0。然后加入节点打开的 Wi-Fi `EH3D-SETUP-xxxxxx`，打开 `http://192.168.4.1/`，输入节点在 USB 控制台上显示的设置码；访问令牌、网络和引脚在面板中设置。这条路径还没有在真实电路板上走过。

## 🧪 测试

主机测试（`build.bat` 或 `./build.sh`，然后 `ctest`）共 14 个程序，全部通过：`core_tests`（22,947 项检查：帧和会话规则）、`test_base`（4,024）、`test_clock`（输出 ok）、`test_settings`（434）、`test_machine`（80）、`test_self_check`（97）、`test_shared`（627）和 `test_shared_eth`（629，以太网板子配置）——统计到 29,367 项检查——另有 `panel_text`（8 种语言共 450 行、使用 349 个键、56 个带文本的固件错误码）和 `task_safety`（13 个任务，小栈上没有设置的大副本）。它们覆盖 CRC 和损坏后重新同步的解码器、令牌登录、上膛、沉默时停止、主轴规则（上限、不反转、延时）、设置及其范围、引脚冲突和保留引脚、用户和会话、网络方案、时钟和 JSON。面板还在浏览器中对 `tools/panel_mock.mjs` 做过测试，那是一个不需要电路板就能提供面板的替身节点。CI 运行 `python -I tools/ci_validate.py` 以及在 Linux 上把警告视为错误的主机测试。两个固件镜像（ESP-IDF 5.5.5）的编译是手工完成的，不属于 CI；没有任何东西在电路板上运行。一次固定种子的运行在工作中途把链路切断 150 次（电缆、程序、Wi-Fi），每次都检查主轴已停、驱动器已断电、队列已清空，并且下一次连接能登录、上电并重新接受其字节。

节点接上硬件当天的自检：`python tools/selftest.py --host 节点 --token TOKEN` 读取节点（版本、状态、设置导出、备用网络、主轴、控制链路），每步一行写入报告；加上 `--active` 并手动输入确认后，还会武装链路、转动主轴并测量停止时间，且总是让节点保持停止状态。其测试在 CI 中对一个玩具节点运行（`python -I -m unittest discover -s tools -p "test_*.py"`）。同一文件夹还有无需电路板即可运行的契约测试（`tools/test_link_contract.py`）：将控制链路的帧、错误代码和默认值与本文档对照，并且在 EH3D-DRILLPRO 位于本仓库旁边时，与驱动该节点的程序对照。手动步骤见 [docs/HARDWARE_CHECKLIST.md](docs/HARDWARE_CHECKLIST.md)。

## 🏗️ 构建与发布

版本号位于 `eh3d.project.json` 和构建中，每个版本在 [CHANGELOG.md](CHANGELOG.md) 中都有条目。`build.sh` / `build.bat` 编译并运行主机测试，`test.sh` / `test.bat` 只运行测试，都在实时面板中进行；两者都不会更改版本。固件镜像由 `tools/build_node.sh`（Windows 上用 ESP-IDF 5.5.5）生成，名为 `eh3d-node-bungard-<版本>-<板子>-{app,complete}.bin`。发布版本提供这些镜像及其签名；还没有烧录过任何镜像。来自 GitHub 的更新已构建，但从未在电路板上对真实的 GitHub 运行过；它只安装带有 EH3D 发布密钥签名的镜像。

## 🩺 故障排除

| 现象 | 处理办法 |
|---|---|
| 无法访问节点 | 九十秒后仍没有地址的节点会重新打开设置网络 `EH3D-SETUP-xxxxxx`；加入它，并在面板中设置接入方式。 |
| 丢失了设置码 | 它只在 USB 控制台上每十五秒显示一次。上电后前三十秒内按住 BOOT 八秒会清除设置和用户，并重新开始设置。 |
| 链路返回 Error 1 或 2 | 未登录或令牌错误：第一帧必须是带有面板（机器页）中设置的访问令牌的 Hello。 |
| Error 3 或 4 | 未上膛（先发送 Arm），或队列已满（等待 Status 显示有空位）。 |
| Error 15、16 或 17 | 急停（停止输入被按下：松开后发送 Arm）、已锁定（错误令牌过多：请等待）或正在更新（正在安装新镜像：请等待重启）。 |
| Error 7 | 上膛的会话沉默超过 `idle_ms`：有长运动排队时请发送 Ping。 |
| Error 9、10 或 11 | 主轴必须先停止才能反转、停止时间太短无法反转，或节点正在完成它所持的作业。 |
| 面板拒绝保存（409 `machine_armed`） | 有程序让机器处于上膛状态；请解除上膛，或按状态页的停止按钮，然后再次保存。 |
| 浏览器对 HTTPS 面板发出警告 | 节点第一次会自行生成证书；在可信网络中使用 `http` 或 `both` 模式，或接受该证书。 |

## 📂 仓库结构

<p align="center">
  <img src="images/repository-structure.svg" alt="EH3D-NODE-BUNGARD 的仓库结构" width="100%">
</p>

<details>
<summary>目录树的文本版</summary>

```text
EH3D-NODE-BUNGARD/
├── core/
│   ├── frame.hpp session.hpp                    帧和会话规则
│   ├── byte_queue.hpp drain.hpp                 字节队列和作业完成
│   ├── node_config.hpp                          机器设置和引脚规则
│   ├── self_check.hpp                           节点对自身状态的判断及其代码
│   ├── node_settings.hpp auth.hpp               设置和用户（共享基础）
│   ├── netplan.hpp json.hpp                     网络方案和 JSON（共享基础）
│   └── release_assets.hpp semver.hpp            发布中哪个文件是这块板子的镜像
├── main/
│   ├── app_main.cpp link_server.cpp             启动和控制链路
│   ├── central_uart.cpp lamps.cpp               串行线路和指示灯
│   ├── spindle.cpp machine_api.cpp              主轴输出和 API
│   ├── web_server.cpp network.cpp               面板服务器、网络（基础）
│   ├── node_store.cpp node_guard.cpp            设置存储、看门狗（基础）
│   └── github_update.cpp entropy.cpp            来自 GitHub 的更新和槽位复制
├── panel/
│   ├── index.html style.css                     页面和侧边菜单布局
│   └── app.js text.js                           页面和8 种语言的文本
├── tests/                                       链路、设置、共享基础和面板文本的主机测试
├── docs/                                        协议、固件、接线、载板、自检代码
├── tools/                                       编译、面板打包、检查、替身节点
├── CMakeLists.txt                               ESP-IDF 工程
├── partitions.csv                               带两个槽的闪存布局
├── sdkconfig.*                                  ESP-IDF 设置和板子配置
├── images/                                      横幅图以及架构和仓库结构图片
├── .github/                                     CI 与发布工作流、Issue 和 PR 模板
├── build.sh build.bat                           在实时面板中编译并运行主机测试
├── eh3d.project.json                            清单：版本、角色、成熟度和构建命令
├── CHANGELOG.md                                 每个版本的变更
├── AGENTS.md                                    修改本仓库的人需要遵守的规则
├── SECURITY.md SUPPORT.md                       如何报告漏洞及在哪里提问
└── CONTRIBUTING.md CODE_OF_CONDUCT.md LICENSE   参与贡献、行为准则和许可证
```

</details>

## 🗺️ 路线图与已知限制

**目前已知的限制**

* 没有任何东西在电路板上运行过：没有烧录镜像，没有在真实节点上做过设置，没有程序与它通信，也没有接到机器上。
* 带有 RS-232 转换器、指示灯输入和主轴驱动器的载板只是纸面上的设计（`docs/BOARD.md`）。
* 节点的急停输入出厂时关闭（载板上留有按钮的位置），从未在电路板上试过；节点只能通过指示灯看到限位开关。
* 来自 GitHub 的更新已构建，但从未在电路板上对真实的 GitHub 运行过；它只安装带有 EH3D 发布密钥签名的镜像。面板只在浏览器中对替身节点看过，没有从电路板上提供过服务。
* 完成所持作业的功能没有在电路板上运行过；其规则已在计算机上测试。
* 只针对 Bungard CCD MTC 和 CCD/2 MTC 机器；ATC 型号不在范围内。

**下一步**

* 给每块板子烧录镜像，完成首次设置，并对照 Rust 库检查链路。
* 绘制并制作载板，连接主轴驱动器和机器。
* 在电路板上试验物理停止输入。
* 在驱动节点的程序中给出令牌证明，从而完全不再接受明文令牌。

## 🌍 语言

README 和文本提供英语、西班牙语、法语、意大利语、德语、汉语、日语和欧洲葡萄牙语版本。

## 🔗 相关项目

* [EH3D-DRILLPRO](https://github.com/JuanenRac/EH3D-DRILLPRO)：钻孔程序；通过 `connection = node` 经由本节点驱动机器
* [EH3D-ROUTEPRO](https://github.com/JuanenRac/EH3D-ROUTEPRO)：铣削程序；共用协议库和机器文件
* [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON)：EH3D 家族的公共部分；节点固件的基础位于那里
* [EH3D-SERVER](https://github.com/JuanenRac/EH3D-SERVER)：EH3D 家族的中心：通过本节点在机器上执行程序和其他客户端的作业

## 📚 文档

* [控制链路](docs/PROTOCOL.md)：帧、登录、上膛、队列、主轴、指示灯以及让机器停止的规则。
* [固件](docs/NODE_FIRMWARE.md)：设置、配置、面板、可回滚的更新、内存和自我保护。
* [接线](docs/WIRING.md)：RS-232 端口、指示灯和主轴驱动器。
* [载板](docs/BOARD.md)：用来绘制原理图的设计。
* [制造试点](docs/FABRICATION_PILOT_zho.md)：一个 `.eh3d` 项目中的节点，从源代码到批次结果（模拟）。
* [变更日志](CHANGELOG.md)
* [范围](docs/SCOPE.md)： 程序的用途、不做什么，以及永远不由它决定的事。
* [需求](docs/REQUIREMENTS.md)： 功能登记表、每项的状态以及证明它的测试。
* [状态](docs/STATUS.md)： 已有的、缺少的和仍未决定的。
* [暂不包含](docs/NOT_YET.md)： 本版本暂不包含的好想法。
* [修改仓库的规则](AGENTS.md)： 修改本仓库的人需要遵守的规则。

## 🤝 参与贡献与社区

* 提交 pull request 之前请运行主机测试（`./build.sh` 或 `build.bat`）和 `python -I tools/ci_validate.py`，全部通过。参见 [CONTRIBUTING.md](CONTRIBUTING.md) 和[行为准则](CODE_OF_CONDUCT.md)。
* README 有八种语言：修改文字时要同步修改全部八个文件，两张图片由 `tools/make_architecture.py` 和 `tools/make_structure.py` 根据 `docs/architecture.json` 和 `docs/structure.json` 绘制。
* 任何会向真实控制单元发送字节的改动，都必须附上在硬件上（或用逻辑分析仪）观察到的情况的说明，以及用模拟器或替身节点做的测试。
* 请私下报告漏洞：[SECURITY.md](SECURITY.md)。问题、想法和报告：electrohobby3d@gmail.com（[SUPPORT.md](SUPPORT.md)）。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 许可证

软件：GPL-3.0-or-later。见 [LICENSE](LICENSE)。套件的硬件设计使用 CERN OHL-S。
