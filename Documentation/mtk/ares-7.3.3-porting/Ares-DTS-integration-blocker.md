# Ares MT6893 board-DTS integration blocker

Target: `7.3.3-mt6893-xiaomi-ares`

## Verified target-tree state

The target branch currently contains the standalone
`arch/arm64/boot/dts/mediatek/ares-wl2866d.dtsi` fragment, but does not
contain `arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi` (the attempted
fetch at this exact path returns GitHub 404).

The target `arch/arm64/boot/dts/mediatek/Makefile` currently lists
`mt6893-xiaomi-chopin.dtb` and has no Ares DTB entry. Therefore the WL2866D
fragment is not yet part of a buildable Ares board target.

The branch's own WL2866D notes cite `Tkpointz/android_kernel_aresin` as an
Ares reference. The public repository describes itself as the kernel for
POCO F3 GT / K40 GE (MTK D1200), so its identity is not sufficient evidence
for Xiaomi Ares (MT6893) board wiring. Do not use that repository alone to
justify Ares bus assignments, GPIOs, panel, power, or touchscreen wiring.

## Safe next step

Before creating the board root or adding a DTB target, obtain and pin an
Ares-specific reference revision whose device identity is independently
established (Xiaomi Ares, MT6893; not Chopin/MT6891 and not a similarly named
aresin device). Then compare its root DTS, included SoC DTSI, pinctrl groups,
I2C controller labels, and board model/compatible strings against the target
tree.

The existing WL2866D fragment's I2C4/I2C7 and GPIO139/140, GPIO124/125
claims remain provisional until that source-provenance check is complete.
Do not wire the fragment into Chopin or add guessed Ares board identifiers.

## Validation status

- Target I2C driver API: one-argument `.probe(struct i2c_client *)` is
  present in this branch's `include/linux/i2c.h`.
- Target OF API: `of_property_read_u16()` is present in
  `include/linux/of.h`, so the 16-bit `offset` fallback is API-compatible.
- Target regulator Kconfig/Makefile contain the WL2866D driver selection.
- No Ares board-root DTS or Ares DTB Makefile entry is present at the paths
  checked above.
- No kernel build or DT compilation was performed in this review.

This is an integration blocker, not a claim that the existing regulator
fragment or hardware wiring has been validated on the device.
