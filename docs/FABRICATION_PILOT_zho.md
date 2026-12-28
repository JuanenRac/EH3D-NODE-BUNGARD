# EH3D-NODE-BUNGARD: 制造试点

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · **中文** · [Português](FABRICATION_PILOT_por.md)

> **本文内容从未在电路板或机器上试过。返回的批次是模拟的。**

一个 `.eh3d` 项目把本节点从源代码带到一个批次的结果：分支 `code`（发布版本的源代码）、`firmware`（已编译的镜像、地址和 esptool 命令）、`assembly`、`test`（自检和硬件检查表）以及 `product`。

## 1. 生成软件包

需要 Python 3.12 或更高版本、git、带发布标签的本仓库、已编译发布版本的文件夹（`dist/release-0.2.0`）以及 [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON) 的 `eh3d-project` 程序。试点只包含 `s3-eth` 电路板。在仓库根目录执行：

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

脚本不编译、不烧录、不发送任何内容。输出文件夹必须为空且位于仓库之外。如果包内某个镜像的 SHA-256 与 `dist/` 中的文件不一致，脚本会停止。

| 文件 | 说明 |
|---|---|
| `pilot.eh3d` | 所有者的项目，已导入模拟批次的结果 |
| `factory.eh3d` | `ems` 配置的已签名软件包：`firmware`、`assembly`、`test`、`product`；不含源代码 |
| `return.eh3d` | 工厂返回的内容（模拟） |
| `PILOT_REPORT.txt` | 镜像的 SHA-256 以及发出和返回的内容 |
| `keys/` | 无密码的测试签名密钥 |

这些密钥是一次性测试密钥。切勿使用发布版本的密钥，完成后删除该文件夹。没有工厂密钥的返回包会被拒绝；脚本会检查这一点。

## 2. 实物测试 (F-1)，待完成

这是在真实电路板上的测试，**尚未**进行。请在没有本仓库的电脑上只使用软件包中的内容：

1. 检查软件包：`eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`。
2. 取出固件和测试计划：`eh3d-project extract-branch factory.eh3d firmware fw` 和 `eh3d-project extract-branch factory.eh3d test test`。
3. 取一块未接任何线的新 ESP32-S3-ETH 电路板。按照 `fw/esptool_steps.txt`：查找端口、写入、校验、按 RESET。
4. 打开 USB 串口控制台（115200），用设置码创建管理员并设置访问令牌。显示的版本必须与软件包一致。
5. 运行只读自检：`python test/selftest.py --host NODE --token TOKEN`。
6. 仅在按装配步骤接线、取下刀具且急停触手可及时：加 `--active` 运行，并按照 `test/HARDWARE_CHECKLIST.md` 操作。
7. 记录批次：在 `lots/<lot>/lot.json`、`units.jsonl` 和 `issues.jsonl` 中写下实际发生的情况（操作员和工位只用代码，绝不写姓名），用 `fabrication create ... production` 放入软件包副本，用自己的密钥以 `--profile return` 导出，再用 `import-results` 导入。

## 3. 限制

**已知阻塞：** 使用 0.2.0 版本的镜像时，脚本会在 `firmware` 分支停止。由于镜像内的 TLS 库含有 PEM 头部文本（其中并没有任何密钥），`eh3d-project` 返回 `the file holds a private key`。在 EH3D-COMMON 能够区分之前，无法生成包含真实镜像的软件包。其余流程已用虚构镜像运行过。

镜像来自指定的发布版本，因此之后 `main` 上的改动不在包内。`verify` 步骤只证明闪存中是该文件。镜像签名随包附带，但用线缆烧录不会检查签名。接线见 [WIRING_AND_FLASHING_zho.md](WIRING_AND_FLASHING_zho.md)。
