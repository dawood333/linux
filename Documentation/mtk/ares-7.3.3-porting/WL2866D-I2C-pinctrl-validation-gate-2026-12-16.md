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
controllers. Their controller IDs are 4 and 7. The controller descriptions
also carry GPIO IDs:
- I2C4: SCL GPIO ID 0x8b (139), SDA GPIO ID 0x8c (140).
- I2C7: SCL GPIO ID 0x7c (124), SDA GPIO ID 0x7d (125).

The Ares WL2866D child nodes do not themselves declare pinctrl states.
The inspected controller definitions likewise do not expose
`pinctrl-names` / `pinctrl-0` properties. Therefore, a new pinctrl state
must not be invented from GPIO numbers alone: confirm the active MT6893
pinctrl driver's expected mux configuration and the board's electrical
configuration before adding one.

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

## Remaining validation gates

1. Build `wl2866d.o` against this exact branch to verify API compatibility.
2. Compile the Ares DTB and check the regulator nodes/phandles.
3. Establish the active I2C4/I2C7 pinmux and pull configuration from the
   MT6893 pinctrl definitions and Ares board evidence before changing DTS.
4. Verify regulator consumers, startup order, and the safety of enabling
   discharge on all four channels on each chip.

No kernel object build, DTB build, I2C transaction, or device test was
performed in this audit. No bootability claim is made.
