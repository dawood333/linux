# Ares FT3658U touchscreen port — source found, API adaptation required

Target: Xiaomi Ares (MT6893)
Target branch: `7.3.3-mt6893-xiaomi-ares`
Target HEAD audited: `b478bc234b54b31aa0dab8b21228d84e2d14ed48`
Reference source: `seriaTvT/kernel_mt6893`
Reference revision: `bad4c12c509245c807837f9b1b909edc31d9c7af`

## Ares board description already present

`arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi` describes the Ares controller on SPI6:

- `compatible = "focaltech,fts"`, chip select 0, 6 MHz;
- reset GPIO 20 and interrupt GPIO 21, falling-edge interrupt;
- pinctrl states `pmx_ts_active`, `pmx_ts_suspend`, `pmx_ts_release`, and `ft3658u_spi_mode`;
- supplies `vdd-supply` and `vcc_i2c-supply`;
- FocalTech properties for reset/IRQ GPIO, 10 contacts, display coordinates and tuning arrays.

These are Ares board values. Keep them unchanged unless verified against Ares hardware.

## Exact controller driver source found

The selected MT6893 reference repository contains the matching FocalTech SPI driver under:

`drivers/input/touchscreen/focaltech_spi/`

Its source includes `focaltech_core.c`, `focaltech_spi.c`, the FT3658U firmware-upgrade implementation, and FT3658U factory-test code. Its Kconfig symbol is `CONFIG_TOUCHSCREEN_FOCALTECH`; the Makefile builds `focaltech_touch.o`. The source declares the SPI match string `focaltech,fts` and identifies the controller as FT3658U.

This is the correct protocol-family source to port; the Novatek NT36xxx driver is not a substitute.

## Concrete target-kernel incompatibilities

The reference driver cannot be copied into the current branch unchanged:

1. The reference `focaltech_core.c` includes `<linux/earlysuspend.h>` and `<drm/mi_disp_notifier.h>`. Neither header exists in the target branch.
2. It includes `../xiaomi/xiaomi_touch.h`, which exists in the target tree, but the Xiaomi touch-feature provider implementation and its Kconfig/Makefile integration are absent. The driver calls `xiaomitouch_register_modedata()` and `xiaomi_touch_set_suspend_state()`.
3. The reference `fts_ts_remove()` returns `int`. The target `struct spi_driver` declares `void (*remove)(struct spi_device *)`; this is a direct function-pointer type mismatch and must be adapted.
4. The target touchscreen Kconfig and Makefile do not source or build `focaltech_spi/`. The target tree currently builds Novatek and other unrelated touchscreen drivers, but no FocalTech FT3658U SPI implementation.

## Port plan

- Preserve the FT3658U SPI transfer and report protocol from the MT6893 reference.
- Port probe/remove and power sequencing to the target kernel APIs.
- Replace early-suspend/display-notifier integration with the target kernel's supported PM/display notification path, or omit those optional hooks without weakening basic suspend/resume.
- Keep Xiaomi touch-feature registration optional; do not make the core input device depend on a missing provider.
- Add a dedicated Kconfig entry and Makefile integration only after the source has been adapted.
- Compile the driver and Ares DTB before claiming functionality; then verify SPI ID, IRQ, reset, regulators, multitouch and suspend/resume on the Ares device.

## Validation status

Source and API inspection only. No compiler run, DTB build, SPI transaction, firmware update or physical-device test has been performed. The FT3658U source blocker is narrowed to a known, matching driver and a finite API/dependency adaptation list; the driver is not yet integrated or proven operational.
