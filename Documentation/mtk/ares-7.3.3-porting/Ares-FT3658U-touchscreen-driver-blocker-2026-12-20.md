# Ares FT3658U touchscreen driver gate

Target: Xiaomi Ares, MediaTek MT6893
Branch audited: `7.3.3-mt6893-xiaomi-ares`
Audited branch head: `85ef08235e7adc01e9c6822836adc8bcf2eeed36`
Date: 2026-12-20

## Finding

The Ares-specific DTS already describes a FocalTech SPI touchscreen under `&spi6` in `arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi`:

- node compatible: `focaltech,fts`
- SPI bus: `spi6`, chip-select 0, 6 MHz
- reset GPIO: 20
- interrupt GPIO: 21, falling edge
- supplies: `mt_pmic_vmch_ldo_reg` and `touch_avdd_i2c_vreg`
- active/suspend/release/SPI pinctrl states and Ares touch-coordinate/tuning properties are present.

This is Ares board data and must be retained as Ares-specific evidence. No Chopin panel or touch wiring was used.

## Driver-side blocker

The target tree has no FocalTech FT3658U SPI driver source or matching registration:

- `drivers/input/touchscreen/Makefile` builds `novatek-nvt-ts.o` and the `NVT36672c/` subtree, but neither is a FocalTech FT3658U implementation.
- `drivers/input/touchscreen/NVT36672c/` is a Novatek NT36xxx driver and is not a substitute for FT3658U.
- `edt-ft5x06.c` has FocalTech-compatible entries for other controller families (FT3518, FT5426, FT5452, FT6236, FT8201 and FT8716/FT8719), but it is an I2C driver and does not bind to the Ares SPI node's `focaltech,fts` compatible.

Therefore the existing DTS node cannot be considered operational merely because its wiring is described. A compatible driver must be ported from an Ares/FT3658U source with its SPI protocol, reset/IRQ sequencing, regulator handling, firmware path and input-coordinate properties reviewed against this kernel's APIs.

## Safe next step

Obtain the exact Ares vendor FT3658U driver source (and any firmware required by that driver), then:

1. identify its actual SPI transfer protocol and compatible string;
2. adapt probe/remove and PM APIs to this 4.19-based target tree;
3. map the already-present Ares GPIO, regulator, pinctrl and touch properties without changing their values;
4. add a dedicated Kconfig/Makefile entry and a binding description;
5. compile the driver and Ares DTB before hardware testing.

Do not repurpose the Novatek driver or copy Chopin's Novatek NT36672C firmware/configuration.

## Validation limits

This was a source-tree/API inventory only. No kernel build, DTB compilation, SPI transaction, interrupt test or physical-device test was performed. The Ares touchscreen is not yet proven functional.
