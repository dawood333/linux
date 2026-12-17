# Ares MT6893 WL2866D and I2C audit — 2026-12-16

## Scope and branch state

Audited the remote branch `7.3.3-mt6893-xiaomi-ares` at
`44f6808b59a7c23e3226a70590b53c9a8453675d`. The branch head was checked
before preparing this note. No source or board files were changed in this run.

This is the Ares MT6893 tree. Chopin/MT6891 board wiring was not used.

## Confirmed WL2866D integration

The active Ares DTS include chain contains the two clients in
`arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi`:

- `&i2c4`, compatible `willsemi,wl2866d1`, address `0x28`.
- `&i2c7`, compatible `willsemi,wl2866d2`, address `0x28`.
- Each client describes offsets 0..3 exactly once and has four channel
  regulator children.
- The active DTSI has consumer references such as `wl2866d1_dvdd2` from
  the panel node. Do not add a second WL2866D fragment to the root DTS.

The target SoC DTS defines labels `i2c4` and `i2c7` as MediaTek I2C
controllers. Their controller IDs are 4 and 7. The controller descriptions carry the vendor driver's GPIO and pad setup
fields, not generic pinctrl states. The exact Ares values in `ares.dts` are:

| Field | I2C4 | I2C7 |
|---|---:|---:|
| `scl-gpio-id` | 139 | 124 |
| `sda-gpio-id` | 140 | 125 |
| `gpio_start` | `0x11D10000` | `0x11D10000` |
| `mem_len` | `0x200` | `0x200` |
| `eh_cfg` | `0x40` | `0x40` |
| `pu_cfg` | `0xB0` | `0xB0` |
| `rsel_cfg` | `0xE0` | `0xE0` |
| `aed` | `0x1a` | `0x1a` |

I2C4 additionally has `ch_offset_default = <0x100>` and
`ch_offset_ccu = <0x200>`; I2C7 does not. Neither controller currently
has `pinctrl-names` / `pinctrl-0`. These vendor-specific controller fields
are real Ares configuration and must be preserved. Do not graft a generic
pinctrl state onto them or infer pad electrical settings from GPIO numbers.
The meanings of `eh_cfg`, `pu_cfg`, and `rsel_cfg` must be checked against
the exact MT6893 I2C driver before changing them.

## Driver/Kconfig review

- `REGULATOR_WL2866D` depends on `I2C && OF` and selects
  `REGMAP_I2C`; the regulator Makefile builds `wl2866d.o` under that
  symbol.
- The driver uses the target tree's one-argument I2C probe form and the
  regulator descriptor's full-node-name matching fields. Source review is
  not a substitute for compilation.
- Its voltage formulas match WL2866D Rev 1.6: DVDD is 0.6 V + code ×
  6 mV; AVDD is 1.2 V + code × 12.5 mV. The advertised ranges correspond
  to codes 0..200 and 0..248 respectively.
- Register 0x02 uses bits 0..3 for per-rail discharge and bit 7 as the
  discharge-function enable; mask 0x8f is consistent with the datasheet.
- Register 0x0e uses bits 0..3 for DVDD1, DVDD2, AVDD1, AVDD2 enables.
  VSET registers are 0x03..0x06.

Datasheet reference: Will Semiconductor, WL2866D Rev 1.6,
register descriptions (especially 0x02, 0x03..0x06 and 0x0e):
https://www.omnivision-group.com/files/product/files/WL2866D-V1.6.pdf

## Additional regulator-constraint cross-check

The active Ares DTSI uses 16-bit `offset` properties, which the driver
explicitly reads with `of_property_read_u16()` after the normal 32-bit
read. The six distinct initial voltage settings currently present are all
on the driver's selector grid:

- DVDD: 1.05 V, 1.26 V, and 1.20 V (6 mV steps from 0.60 V).
- AVDD: 2.80 V and 2.70 V (12.5 mV steps from 1.20 V).

The child `regulator-min-microvolt` / `regulator-max-microvolt` intervals
cover the full supported range for each channel. The custom `init-voltage`
property is checked against both the selector grid and those intervals
before it is programmed.

## Remaining validation gates

1. Build `wl2866d.o` against this exact branch to verify API compatibility.
2. Compile the Ares DTB and check the regulator nodes/phandles.
3. Trace `eh_cfg`, `pu_cfg`, and `rsel_cfg` through the exact MT6893 I2C
   driver and pad implementation; change them only with board evidence.
4. Verify regulator consumers, startup order, and the safety of enabling
   discharge on all four channels on each chip.

No kernel object build, DTB build, I2C transaction, or device test was
performed in this audit. No bootability claim is made.
