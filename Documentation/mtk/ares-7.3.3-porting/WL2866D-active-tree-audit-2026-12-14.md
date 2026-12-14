# Ares MT6893 WL2866D active-tree audit (2026-12-14)

Target: `7.3.3-mt6893-xiaomi-ares`

## Branch state

Compared `7.3.3-mt6893-xiaomi-ares` against
`7.3.3-mt6893-xiaomi-chopin` before editing. The Ares branch was 98
commits ahead and 0 behind at the time of this audit. No branch ref was
moved and no existing file was modified in this change.

## Corrected integration finding

The active root `arch/arm64/boot/dts/mediatek/ares.dts` includes
`mediatek/ares-mt6893.dtsi` at its end. That included file already
declares both WL2866D devices:

- WL2866D1: `&i2c4`, address `0x28`, compatible
  `willsemi,wl2866d1`, with four regulator children.
- WL2866D2: `&i2c7`, address `0x28`, compatible
  `willsemi,wl2866d2`, with four regulator children.

The child offsets are encoded as 16-bit values, which the current driver
explicitly supports. Each chip has offsets 0..3 exactly once and the
expected channel names. The eight init-voltage values match the Ares
reference DTSI (including WL2866D1 DVDD2 = 1.26 V).

Therefore, the separate `ares-wl2866d.dtsi` is NOT the missing integration
step. It describes the same two I2C clients and must not be included in
addition to `ares-mt6893.dtsi`: doing so would define duplicate clients at
0x28 on I2C4 and I2C7. Earlier port notes that described the WL2866D
devices as absent from the active root include chain were incomplete.

## Driver and datasheet checks

The current driver maps channel offset 0..3 to enable-register 0x0E bits
0..3, matching the WL2866D Rev. 1.6 register map. VSET registers are 0x03
through 0x06. Voltage formula/ranges match the datasheet:

- DVDD: 0.600 V + code * 0.006 V, codes 0..200 (201 selectors).
- AVDD: 1.200 V + code * 0.0125 V, codes 0..248 (249 selectors).

Register 0x02 discharge controls are bits 0..3, and the datasheet says
bit 7 must be set when the discharge function is used. Current probe
updates mask/value 0x8f, preserving bits 4..6 while enabling discharge
for all four channels. This register mapping is datasheet-grounded, but
whether all four output discharge resistors should be enabled on Ares is a
board policy/electrical question; the vendor reference's intended policy
must be checked before changing it.

The driver performs a four-child static preflight, snapshots registers
0x02, 0x03..0x06 and 0x0e, and attempts best-effort restoration if a later
registration fails. This reduces partial-probe damage but does not make
I2C writes transactional; a bus failure can also prevent restoration.

## Pinmux/electrical gate

The separate fragment contains explicit function-1 pinmux states for
GPIO139/140 (I2C4) and GPIO124/125 (I2C7). The Ares reference DTS confirms
the controller/pin associations, but its active `ares-mt6893.dtsi` WL
nodes do not currently attach those states. The fragment's pinmux-only
states omit pull-up and drive-strength assumptions, correctly avoiding
unsupported electrical guesses.

Before changing the active nodes, inspect the full Ares pinctrl/controller
configuration and board-level pull-up evidence. Do not append the fragment
as a duplicate. If the existing controller configuration is incomplete,
move only the confirmed pinctrl states into a non-duplicating Ares include
or attach them to the existing I2C controller nodes after confirming
there is no conflicting `pinctrl-names` / `pinctrl-0` assignment.

## Validation status and next action

- Repository source and active include chain: inspected.
- Datasheet register map and voltage formulas: checked against WL2866D
  Rev. 1.6.
- Kernel build: NOT run.
- DTB compilation: NOT run.
- I2C waveform, pull-up, chip revision, voltage readback and rail sequencing:
  NOT hardware-verified.

Next safe step is to inspect existing Ares I2C4/I2C7 pinctrl states and
the vendor board's electrical configuration, then compile the active
`ares.dtb` and regulator object in a provisioned build environment.
Do not claim regulator bring-up or device bootability until hardware tests
confirm it.

Datasheet: https://www.omnivision-group.com/files/product/files/WL2866D-V1.6.pdf
