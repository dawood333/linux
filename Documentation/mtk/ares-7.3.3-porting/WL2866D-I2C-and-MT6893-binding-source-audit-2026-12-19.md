# Ares MT6893 WL2866D and I2C source audit — 2026-12-19

Target: `7.3.3-mt6893-xiaomi-ares`
Reference: `7.3.3-mt6893-xiaomi-chopin` (generic kernel/API reference only)

This note records a source-level audit of the Ares branch. It does not claim a kernel build, DTB build, or device test.

## Active regulator nodes

`arch/arm64/boot/dts/mediatek/ares-mt6893.dtsi` defines the two WL2866D clients:

- `&i2c4`: compatible `willsemi,wl2866d1`, address `0x28`, four child channels.
- `&i2c7`: compatible `willsemi,wl2866d2`, address `0x28`, four child channels.

The child offsets are explicitly encoded as 16-bit cells (`/bits/ 16`). The driver first attempts a u32 read and then falls back to u16, which is necessary for this existing DTS encoding. Do not change the property width without updating both validation and registration paths.

The active DTSI has explicit `init-voltage` values. They are within the driver's selector grids:
- DVDD: 600,000–1,800,000 uV in 6,000 uV increments.
- AVDD: 1,200,000–4,300,000 uV in 12,500 uV increments.

The four channel offsets map to VSET registers 0x03–0x06; enable bits are selected by channel offset in register 0x0e. The driver exposes 201 DVDD selectors and 249 AVDD selectors.

## I2C4 / I2C7 board wiring

The controller labels and GPIO IDs are present in `ares.dts`:

| Controller | id | SCL GPIO | SDA GPIO | controller register |
|---|---:|---:|---:|---|
| `i2c4` | 4 | 139 | 140 | 0x11d02000 |
| `i2c7` | 7 | 124 | 125 | 0x11d03000 |

Both controller nodes use the vendor MediaTek I2C binding fields `scl-gpio-id`, `sda-gpio-id`, `gpio_start`, `mem_len`, `eh_cfg`, `pu_cfg`, and `rsel_cfg`. The Ares tree does not express these controller configurations as conventional `pinctrl-names` / `pinctrl-0` states. Therefore, adding generic pinctrl states based solely on the GPIO numbers would be an unsupported change. Preserve the existing controller-specific configuration unless the matching MT6893 I2C driver proves a required change.

## Driver/API review

The current `drivers/regulator/wl2866d.c` uses:
- one-argument I2C `.probe(struct i2c_client *)`, matching this branch's `struct i2c_driver`;
- `struct regulator_desc.of_match_full_name`, present in this branch's regulator header;
- regmap-I2C and 8-bit register/value configuration;
- range checks for the DVDD and AVDD selector grids;
- a preflight pass that checks all four channel offsets before programming the device;
- a register snapshot/restore path for probe failures.

The Kconfig entry depends on I2C and OF and selects REGMAP_I2C; the Makefile includes `wl2866d.o` under `CONFIG_REGULATOR_WL2866D`.

This is source/API inspection only. It does not establish that register semantics, discharge behavior, electrical current limits, or regulator sequencing have been validated on physical hardware. In particular, the driver currently sets the discharge mask during probe; changing that policy requires board/datasheet confirmation.

## Outstanding MT6893 binding blocker

The root file `ares.dts` declares model `ARES` and compatible `mediatek,MT6893`, but its include list and pinctrl node use MT6885-labelled binding headers/compatible strings (including `mt6885-pinfunc.h` and `mediatek,mt6885-pinctrl`). The same source file also retains an MT6885 SoC header comment.

These names alone do not prove the numeric binding definitions are wrong, but they are not sufficient evidence that the bindings are correct for MT6893. Do not globally rename or replace them. Before changing them, compare every referenced pin function, clock ID, GCE ID, LARB port, and MSDC ID against the Ares MT6893 reference and the matching controller drivers. A bulk substitution would risk silently changing hardware encodings.

## Validation still required

1. Build `wl2866d.o` with the Ares branch configuration.
2. Preprocess and compile `ares.dtb` with the branch's generated headers and DTC.
3. Check the resulting DTB for both WL2866D I2C clients and all eight channel children.
4. Validate regulator constraints and consumer phandles against the complete Ares include tree.
5. Confirm discharge and sequencing behavior against the exact WL2866D datasheet revision and board measurements.

No DTS, driver, or binding source was changed by this audit.
