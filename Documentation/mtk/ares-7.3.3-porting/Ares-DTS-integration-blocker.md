# Current-state correction — 2026-12-18

This correction supersedes the stale “Verified target-tree state” and first-pass
blocker statements below. The branch was re-fetched at
`4b49fec1d7cb0d4b38697073e976e8bccb97a52b` before this edit.

## Current verified tree

- `arch/arm64/boot/dts/mediatek/ares.dts` exists and has
  `model = "ARES"` and `compatible = "mediatek,MT6893"`.
- Its final include is `mediatek/ares-mt6893.dtsi`.
- `arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi` exists on this branch;
  it is not a 404.
- The Ares DTS Makefile contains `ares.dtb` and
  `DTC_FLAGS_ares += -@`.
- The active Ares board include contains the two WL2866D clients:
  WL2866D1 at `&i2c4`, address `0x28`, and WL2866D2 at `&i2c7`,
  address `0x28`. Each client describes offsets 0..3.
- In the Ares root DTS, the I2C4 controller is configured with SCL/SDA
  GPIO139/140; I2C7 uses GPIO124/125. These are vendor controller fields
  (`scl-gpio-id`, `sda-gpio-id`, `gpio_start`, `eh_cfg`,
  `pu_cfg`, `rsel_cfg`, etc.), not generic pinctrl states.
- The target `include/linux/i2c.h` defines the one-argument
  `i2c_driver.probe(struct i2c_client *)` callback used by
  `wl2866d.c`. The regulator header contains `of_match_full_name`.
  This is API source inspection, not a compiler result.

## Validation still outstanding

No kernel or DTB build was run in this audit. Do not infer successful
compilation from the Makefile entry. The WL2866D discharge policy and
electrical board constraints still need Ares evidence; do not alter them
based on Chopin. The Ares touchscreen/panel nodes and their dependencies
must be reviewed separately before any enablement or wiring changes.

The historical notes below are retained for provenance only; any statement
that the Ares DTSI is absent or that the Makefile lacks `ares.dtb` is
superseded by this correction.

---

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

The branch's original WL2866D notes cite `Tkpointz/android_kernel_aresin`.
That repository identifies itself as POCO F3 GT / K40 GE (MTK D1200), so it
is not, by itself, acceptable evidence for Xiaomi Ares (MT6893) wiring.

## Independently identified Ares reference

A suitable Ares-specific kernel reference has now been located:
`xiaomi-mt6893-dev/kernel_xiaomi_mt6893`, pinned at commit
`aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f`.

- [Ares root DTS](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/arch/arm64/boot/dts/mediatek/ares.dts)
  includes `mediatek/ares-mt6893.dtsi`, sets `model = "ARES"`, and sets
  `compatible = "mediatek,MT6893"`.
- [Ares board DTSI](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi)
  includes `mediatek/xiaomi-mt6893-common.dtsi` and
  `mediatek/cust_mt6893_camera.dtsi`, then carries Ares-specific board
  nodes. The reviewed source includes Focaltech SPI6 touchscreen wiring
  (GPIO20 reset, GPIO21 interrupt), the touch supply arrangement, and
  WL2866D1 on I2C4 / WL2866D2 on I2C7, both at 0x28.
- The root DTS and board DTSI are distinct from Chopin's MT6891 board file.
  The reference repository also contains separate `chopin-mt6891.dtsi`
  and `ares-mt6893.dtsi` files.

This establishes a real Ares/MT6893 source for the next porting stage. It
does **not** make the 818-line vendor board DTSI directly drop-in compatible
with this 7.3.3 target: its common/camera includes and referenced labels must
be mapped to the target tree first. In particular, do not replace the target
SoC DTSI with the vendor common DTSI, and do not copy unrelated board nodes
without tracing every referenced label, pin, regulator and controller.

## First-pass dependency audit

The Ares board DTSI is not self-contained: its two includes expand the
reference input to 2,454 lines (`ares-mt6893.dtsi`,
`xiaomi-mt6893-common.dtsi`, and `cust_mt6893_camera.dtsi`). A textual
label/reference inventory across those three files found 13 external labels
not defined by the target SoC DTSI or the target Chopin board DTS:

- `mmc0_pins_default`, `mmc0_pins_uhs`
- `mt6359regulator`
- `nfc_clk_req_active`, `nfc_clk_req_suspend`
- `wl2866d1_dvdd1`, `wl2866d1_dvdd2`,
  `wl2866d1_avdd1`, `wl2866d1_avdd2`
- `wl2866d2_dvdd1`, `wl2866d2_dvdd2`,
  `wl2866d2_avdd1`, `wl2866d2_avdd2`

This is a source-level inventory, not a DTC diagnostic: some WL2866D
child labels are expected to be replaced by the target's Ares fragment,
and the remaining labels may be supplied by additional target includes or
need an explicit port. It is enough to show that simply adding the 818-line
vendor DTSI or changing the root DTS include would be unsafe. Resolve each
label deliberately before declaring a DTB target buildable.

## Touchscreen driver audit

The Ares DTS reference binds `focaltech,fts` on SPI6. The matching reference
kernel driver is the vendor `drivers/input/touchscreen/focaltech_spi`
implementation. Its config selects `FTS_CHIP_TYPE = _FT3658U`, enables the
driver's pinctrl path, and uses custom power handling. Its Kconfig symbol is
`CONFIG_TOUCHSCREEN_FOCALTECH`; its Makefile links multiple objects for the
core, SPI transport, gesture, ESD, firmware upgrade and tests.

The target branch has neither `drivers/input/touchscreen/focaltech_spi/`
nor the `TOUCHSCREEN_FOCALTECH` Kconfig/Makefile integration. The reference
driver core also includes `<drm/mi_disp_notifier.h>` when `CONFIG_DRM` is
enabled, but that header is absent from the target tree. Therefore adding
only the Ares SPI6 DT node would leave an unbound device, while copying the
driver directory verbatim is not a safe port. The notifier/suspend integration
must be adapted to APIs actually present in this target kernel, and the full
driver's remaining source dependencies must be audited before enabling it.

Pinned reference files:
- [FocalTech SPI core](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/input/touchscreen/focaltech_spi/focaltech_core.c)
- [SPI transport](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/input/touchscreen/focaltech_spi/focaltech_spi.c)
- [Driver Kconfig](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/input/touchscreen/focaltech_spi/Kconfig)
- [Driver Makefile](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/input/touchscreen/focaltech_spi/Makefile)

## Display and charging driver audit

The pinned Ares DTSI identifies the panel as
`k10_42_02_0a_dsc_cmd,lcm` on DSI0. The reference kernel has a dedicated
`DRM_PANEL_K10_42_02_0A_DSC_CMD` driver
(`panel-k10-42-02-0a-dsc-cmd.c`) and a corresponding Kconfig/Makefile entry.
The target branch search found neither this compatible nor the panel config
symbol. The Ares panel node also depends on Ares GPIO/reset/TE wiring and the
WL2866D supply labels, so importing the panel driver alone is insufficient.

The Ares DTSI also declares `ti,bq2597x-master`, `ti,bq2597x-slave`,
`xm,xmusb350-charger`, and `xiaomi,cp-qc30`. The target branch search
found no matching compatibles/drivers for these identifiers. The Ares
reference supplies matching driver sources in its power-supply tree,
including the Ares-specific BQ2597x and XMU SB350 paths. These are not safe
to enable by DTS-only changes: their Kconfig dependencies, charger-class
interfaces, PMIC/USB-PD coordination, interrupt GPIOs and power-supply
consumers must be ported and checked together. Do not copy Chopin charger
wiring merely because its SoC family is similar.

Pinned reference:
- [Ares panel driver](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/gpu/drm/panel/panel-k10-42-02-0a-dsc-cmd.c)
- [Panel Kconfig](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/gpu/drm/panel/Kconfig)
- [Ares XMU SB350 driver](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/power/supply/mediatek/charger_ares/xmusb350.c)
- [Ares BQ2597x driver](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/power/supply/ti_ares/bq2597x_charger.c)
- [Ares charge-pump driver](https://github.com/xiaomi-mt6893-dev/kernel_xiaomi_mt6893/blob/aeb1327b1c73dfe71c4d0e184e5c1c419ee7291f/drivers/power/supply/ti_ares/cp_qc30.c)

## Safe next step

Port the Ares root identity and board-specific blocks incrementally against
the target `mt6893.dtsi`. Resolve the dependency inventory and split the
result into independently reviewable groups: touch/display, power/regulators,
I2C peripherals, storage/reserved memory, and camera. For touch, first adapt
the FT3658U driver's notifier/power dependencies and establish a clean
compile before adding its SPI6 board node. Add the Ares DTB Makefile entry
only after the root DTS resolves all references and can be compiled.

The existing WL2866D fragment is an Ares-only adaptation. Keep it separate
from the Chopin board file. Its I2C4/I2C7 pinmux and GPIO assignments must
remain traceable to Ares evidence; do not infer any board wiring from Chopin.

## Validation status

- Target I2C driver API: one-argument `.probe(struct i2c_client *)` is
  present in this branch's `include/linux/i2c.h`.
- Target OF API: `of_property_read_u16()` is present in
  `include/linux/of.h`, so the 16-bit `offset` fallback is API-compatible.
- Target regulator Kconfig/Makefile contain the WL2866D driver selection.
- No Ares board-root DTS or Ares DTB Makefile entry is present at the paths
  checked above.
- No kernel build or DT compilation was performed in this review.
- No device boot or hardware validation is claimed.

This is an integration blocker with an identified Ares source, not a claim
that the target driver, full board DTS, or hardware wiring has been validated
on the device.


## Ares DT source integration update (2026-12-10)

The Ares DT source is now based on the pinned MT6893 SoC description rather than the
Chopin board DTSI. The branch contains the pinned Ares board fragment, MT6893 common
fragment, camera fragment, and the matching MT6893 SoC source as a retained reference.
The active `ares.dts` uses the MT6893 SoC source as its base and includes the Ares board
fragment. The DTB Makefile now has an `ares.dtb` target and `-@` symbols enabled.

Imported dependencies include the MT6360/MT6359P/MT6315 PMIC descriptions, battery
properties/table, MMC pin configuration, and the required MT6885-family MT6893 platform
binding headers used by this source tree.

Two reference includes were deliberately disabled:
- `cust_mt6893_touch.dtsi`: this is the generic Goodix I2C/SPI touch variant; the Ares
  board fragment defines the Focaltech SPI6 wiring instead.
- `k6893v1_64/cust.dtsi`: this file is not present in the pinned public source tree.

A static label-reference scan across the Ares overlay, MT6893 base and imported PMIC/
battery dependencies found no unresolved labels after comments were excluded. This is
not a substitute for preprocessing, DTC compilation, kernel build, or device testing.
The panel, Focaltech driver adaptation, charger drivers, and their kernel Kconfig/
Makefile dependencies remain separate porting tasks. Do not treat the DTB as boot-tested.

## Active-tree re-audit (2026-12-12)

The branch has advanced since the earlier blocker text. A fresh comparison against
`7.3.3-mt6893-xiaomi-chopin` reports the Ares branch **96 commits ahead, 0 behind**
(the merge base is `f1c79a79ea9dc832e2221e80dff815d0c258e919`). The active root
`arch/arm64/boot/dts/mediatek/ares.dts` now sets:

- `model = "ARES"`
- `compatible = "mediatek,MT6893"`

and includes `mediatek/ares-mt6893.dtsi` at the end. The latter is the active Ares
board overlay and already contains the two Ares WL2866D device nodes:
`wl2866d1_pm` on `&i2c4` and `wl2866d2_pm` on `&i2c7`, each at address
`0x28`, with four channel children and the eight reference init voltages.

The separate `ares-wl2866d.dtsi` fragment is **not included** by the active root
DTS. Do not blindly add it: doing so would instantiate a second pair of devices at
the same bus addresses. The fragment is an alternative, cleaned-up board fragment,
not an additional overlay to layer on top of the existing vendor-derived Ares
overlay. A deliberate migration would first remove/replace the corresponding nodes
in `ares-mt6893.dtsi`, then include the fragment, and only then run DTC.

The active controller labels and GPIO IDs were independently re-read in both the
active Ares DTS and target `mt6893.dtsi`: I2C4 uses GPIO139/140 and I2C7 uses
GPIO124/125. The standalone fragment applies mux function 1 to those four pins.
This is pinmux evidence, not electrical pull-up/drive validation.

The current WL2866D driver exposes 201 DVDD selectors (600000–1800000 uV at
6000-uV steps) and 249 AVDD selectors (1200000–4300000 uV at 12500-uV steps).
Its channel names match the Ares reference's `regulator-name` values. The target
`regulator_desc` header contains `of_match_full_name`, and the regulator core's
direct `.set_voltage` path consumes the selector returned by that callback and
uses `.list_voltage` to determine the selected voltage. The driver/header API
review therefore found no source-level mismatch in these specific areas.

**Still unverified:** no provisioned target build environment was available through
the repository inspection session, and no kernel compilation, DT preprocessing,
DTC run, I2C transaction, or device test was performed. In particular, the current
Ares root DTS has not been shown to compile; its 8k-line vendor-derived content and
the existing label-dependency inventory still require a real DTC pass. Do not
describe the WL2866D devices as runtime-validated merely because their nodes are
present in source.


## Active root and binding-header audit (2026-12-13)

A fresh branch-head check found the Ares branch still at
`850234de3b561e966887047dd49bfdc67b2576b5`; no concurrent commit had advanced
the branch during this audit. The Ares board root and DTB target do exist:
`arch/arm64/boot/dts/mediatek/ares.dts` is listed as `ares.dtb` in the
MediaTek DT Makefile, with `DTC_FLAGS_ares += -@`. Its root identity is
`model = "ARES"` and `compatible = "mediatek,MT6893"`.

A significant source-level review item remains: the first 30 lines of
`ares.dts` carry an inherited comment saying “MT6885 SoC device tree source”
and include MT6885-named binding headers (larb-port, gce, pinfunc, clock, and
MSDC). The retained `mt6893-ares-reference.dts` has the same header set, so
these names alone do not prove the bindings are wrong or justify renaming them.
They do mean the board root must be checked against the actual MT6893 pinfunc,
clock, GCE, LARB and MSDC definitions before claiming the Ares root is a clean
MT6893 port. Do not bulk-replace MT6885 header names based only on the comment.

The active `ares-mt6893.dtsi` contains board-level Focaltech SPI6 wiring and
WL2866D nodes, while the SoC `mt6893.dtsi` provides the controller labels.
The standalone WL2866D fragment remains an alternative and must not be layered
on top of those existing devices. No source code or DTS was changed in this run:
without a provisioned checkout/build toolchain and a binding-by-binding audit,
a speculative header substitution or regulator-node rewrite would be unsafe.

Validation performed in this run was remote source inspection only: branch ref,
recent commit history, the Ares root identity, DT Makefile target, regulator
source, Ares board overlay, SoC DTS, and the porting notes were read. No compiler,
preprocessor, DTC, kernel build, or hardware test was run. The earlier statements
in this document that no Ares root DTS or DTB Makefile entry exists are obsolete;
the active-tree updates above supersede them.
