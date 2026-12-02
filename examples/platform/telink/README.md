# Telink Matter Example Platform

Shared build logic and platform code used by all Telink Matter examples
(`examples/*/telink`).

## Flash layout overlays

Each example includes [`common.cmake`](./common.cmake), which selects the DTS
overlay that defines the flash partition layout. The overlay name is derived
from the board target, the flash size and the compression mode:

```text
src/platform/telink/${BASE_BOARD}_${FLASH_SIZE}_flash${FLASH_LAYOUT_SUFFIX}.overlay
```

-   `BASE_BOARD` is the board target with the `_retention` suffix and any `_vN`
    suffix removed (for example `tl3238x_retention` -> `tl3238x`).
-   `FLASH_SIZE` defaults to `2m` (`4m` for `tlsr9118bdk40d`) and can be
    overridden with `-DFLASH_SIZE=4m`.
-   `FLASH_LAYOUT_SUFFIX` is `_lzma` when `CONF_FILE` contains `lzma` or
    `CONFIG_COMPRESS_LZMA=y`; otherwise it is empty.
-   If the resulting file does not exist, only the board overlay
    `src/platform/telink/${BOARD}.overlay` (when present) is applied.

A board-specific Kconfig fragment `src/platform/telink/${BOARD}.conf` is added
automatically when it exists.

Because the overlays live under `src/platform/telink/`, they are shared by all
examples.

## TL7218X ML7G / ML7M module boards

The TL7218X is available as two 2 MB flash module boards:

| Board target   | UART0 TX | UART0 RX |
| -------------- | -------- | -------- |
| `tl7218x_ml7g` | PF1      | PF2      |
| `tl7218x_ml7m` | PB6      | PB7      |

The dedicated flash overlays are selected automatically for these board
targets:

-   `src/platform/telink/tl7218x_ml7g_2m_flash.overlay`
-   `src/platform/telink/tl7218x_ml7g_2m_flash_lzma.overlay`
-   `src/platform/telink/tl7218x_ml7m_2m_flash.overlay`
-   `src/platform/telink/tl7218x_ml7m_2m_flash_lzma.overlay`

The standard and LZMA layouts are identical for ML7G and ML7M; the board
differences are described by the board DTS in `tl_zephyr`
(`boards/telink/tl721x/tl7218x_ml7g.dts` and `tl7218x_ml7m.dts`).

### 2 MB flash layout (no LZMA)

Selected when LZMA is not enabled, for example by the default lighting-app
configuration.

| Partition      | Offset       | Size     |
| -------------- | ------------ | -------- |
| `mcuboot`      | `0x00000000` | `0x15000` |
| `image-0`      | `0x00015000` | `0xe5000` |
| `image-1`      | `0x000fa000` | `0xe6000` |
| `user_rfu`     | `0x001e0000` | `0x4000`  |
| `matter-nvs`   | `0x001e4000` | `0x8000`  |
| `user`         | `0x001ec000` | `0xc000`  |
| `secure`       | `0x001f8000` | `0x1000`  |
| `user_config`  | `0x001f9000` | `0x1000`  |
| `dual-mode`    | `0x001fa000` | `0x2000`  |
| `dac-keypair`  | `0x001fc000` | `0x1000`  |
| `factory-data` | `0x001fd000` | `0x1000`  |
| `vendor-data`  | `0x001fe000` | `0x2000`  |

### 2 MB flash layout (LZMA, OTA + BT DFU)

| Partition        | Offset       | Size      |
| ---------------- | ------------ | --------- |
| `mcuboot`        | `0x00000000` | `0x15000` |
| `image-0`        | `0x00015000` | `0x120000` |
| `image-0-matter` | `0x00015000` | `0xe5000` |
| `image-0-zb`     | `0x000fa000` | `0x36000` |
| `image-0-trailor` | `0x00130000` | `0x5000`  |
| `image-1`        | `0x00135000` | `0xab000` |
| `user_rfu`       | `0x001e0000` | `0x4000`  |
| `matter-nvs`     | `0x001e4000` | `0x8000`  |
| `zigbee-nvs`     | `0x001ec000` | `0xc000`  |
| `secure`         | `0x001f8000` | `0x1000`  |
| `user_config`    | `0x001f9000` | `0x1000`  |
| `dual-mode`      | `0x001fa000` | `0x2000`  |
| `dac-keypair`    | `0x001fc000` | `0x1000`  |
| `factory-data`   | `0x001fd000` | `0x1000`  |
| `vendor-data`    | `0x001fe000` | `0x2000`  |

## Build

Any Telink example can be built for these board targets. For example:

```bash
cd examples/lighting-app/telink
west build -p -b tl7218x_ml7g -d build_tl7218x_ml7g
west build -p -b tl7218x_ml7m -d build_tl7218x_ml7m
```

With the default lighting-app configuration (no OTA), the firmware image is:

```text
build_tl7218x_ml7g/zephyr/zephyr.bin
build_tl7218x_ml7m/zephyr/zephyr.bin
```

For an OTA + BT DFU + LZMA build, lighting-app provides a ready-made Kconfig
fragment:

```bash
cd examples/lighting-app/telink
west build -p -b tl7218x_ml7g -d build_tl7218x_ml7g_lzma -- \
  -DCONF_FILE="prj.conf boards/tl7218x_2m_flash_ota_lzma.conf" \
  -DCONFIG_CHIP_DEVICE_SOFTWARE_VERSION=1
```

For examples without a dedicated LZMA OTA fragment, enable
`CONFIG_COMPRESS_LZMA=y` together with the OTA options required by that example;
the `_lzma` overlay is selected automatically.

Depending on the configuration, the build outputs are:

| File                        | Purpose                        |
| --------------------------- | ------------------------------ |
| `zephyr/zephyr.bin`         | Flash directly for non-OTA builds |
| `zephyr/merged.bin`         | Flash for OTA/MCUboot builds   |
| `zephyr/merged_dfu.lzma.bin`| DFU over BLE SMP               |
| `zephyr/matter.ota`         | OTA update image               |

The UART console runs at 115200 8N1.
