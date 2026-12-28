# EH3D-NODE-BUNGARD: manufacturing pilot

**English** · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **Nothing here has been tried on a board or a machine. The lot that comes back is simulated.**

One `.eh3d` project carries this node from its sources to the results of a lot: the branches `code` (sources of the release), `firmware` (the built images, their addresses and the esptool commands), `assembly`, `test` (the self-test and the hardware checklist) and `product`.

## 1. Make the package

You need Python 3.12 or later, git, this repository with its release tags, the folder of a built release (`dist/release-0.2.0`) and the `eh3d-project` program of [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). Only the board `s3-eth` is in the pilot. From the root of this repository:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

The script compiles, flashes and sends nothing. The output folder must be empty and outside the repository. It stops if an image of the package is not the file of `dist/` by SHA-256.

| File | What it is |
|---|---|
| `pilot.eh3d` | The project of the owner, with the results of the simulated lot imported |
| `factory.eh3d` | Signed package of the profile `ems`: `firmware`, `assembly`, `test`, `product`; no sources |
| `return.eh3d` | What the factory sends back (simulated) |
| `PILOT_REPORT.txt` | SHA-256 of the images and what left and came back |
| `keys/` | Test signature keys, with no password |

The keys are throw-away test keys. Never use the keys of the releases, and delete the folder when you finish. A return without the key of the factory is refused; the script checks it.

## 2. Physical test (F-1), pending

This is the test on a real board. It has **not** been done. Use only what the package holds, on a computer without this repository:

1. Check the package: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Take the firmware and the test plan out: `eh3d-project extract-branch factory.eh3d firmware fw` and `eh3d-project extract-branch factory.eh3d test test`.
3. Take a new ESP32-S3-ETH board with nothing wired to it. Follow `fw/esptool_steps.txt`: find the port, write, verify, press RESET.
4. Open the USB serial console (115200), create the administrator with the set-up code and set the access token. The version shown must be the one of the package.
5. Run the read-only self-test: `python test/selftest.py --host NODE --token TOKEN`.
6. Only with the wiring of the assembly steps, the tool out and the emergency stop in reach: run it with `--active` and follow `test/HARDWARE_CHECKLIST.md`.
7. Write the lot: `lots/<lot>/lot.json`, `units.jsonl` and `issues.jsonl` with what really happened (codes for operator and station, never names), put it into a copy of the package with `fabrication create ... production`, export it with `--profile return` and your own key, and import it with `import-results`.

## 3. Limits

**Known blocker:** with the images of release 0.2.0 the script stops at the `firmware` branch. `eh3d-project` answers `the file holds a private key`, because the TLS library inside the images holds the PEM header texts (no key is in them). Until EH3D-COMMON tells those apart, no package with the real images can be made. The rest of the flow was run with invented images.

The images are those of the release given, so changes on `main` after it are not in the package. The `verify` step only proves that the flash holds the file. Signatures of the images are included but flashing by cable does not check them. The wiring is described in [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md).
