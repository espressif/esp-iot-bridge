# Porting Guide

The Linux SPI and SDIO host kernel module (`host_driver/linux/host_driver/esp32`) is based on [esp-hosted-mcu v3.1.0](https://github.com/espressif/esp-hosted-mcu/tree/v3.1.0), matching the default `CONFIG_BRIDGE_DRIVER_V3_1=y` firmware driver.

> **WARNING: The v3.1.0 driver (`CONFIG_BRIDGE_DRIVER_V3_1=y`) and the legacy driver (`CONFIG_BRIDGE_DRIVER_LEGACY=y`) are NOT compatible with each other. To upgrade to the v3.1.0 driver, both the Slave and the Host (Linux or MCU) must upgrade their drivers together.**
>
> For backward compatibility with existing systems using `CONFIG_BRIDGE_DRIVER_LEGACY=y`, the original `esp-hosted-fg` Linux host driver is preserved under [`legacy/`](legacy/).

## Build and Load (Linux Host)

1. Build the kernel module (`spi` or `sdio`):
   ```bash
   cd host_driver/linux/scripts
   ./build.sh -t spi    # or: ./build.sh -t sdio
   ```
   Or directly via `make`:
   ```bash
   cd host_driver/linux/host_driver/esp32
   make target=spi      # or: make target=sdio
   ```
2. Load the kernel module:
   ```bash
   cd host_driver/linux/scripts
   sudo ./load.sh -t spi   # or: sudo ./load.sh -t sdio
   ```
3. Configure `ethsta0` MAC address and bring up the interface:
   ```bash
   cd host_driver/linux/host_control
   ./ethsta0_config.sh <MAC_ADDRESS>
   ```
   Then obtain an IP via DHCP (`sudo dhclient ethsta0`) or use `./ethsta0_static_config.sh <MAC_ADDRESS>`.

## Notes

- **SDIO Mode**: The v3.1.0 Linux SDIO kernel module (`esp32_sdio.ko`) requires SDIO `SW_AGGR` mode on the ESP slave (`CONFIG_BRIDGE_SLAVE_SDIO_MODE_SW_AGGR=y`, enabled by default).
- **ESP MCU Host**: For connecting an ESP MCU host (including ESP32-P4 over SPI or SDIO with Ethernet/USB LAN, and other ESP chips over SPI) instead of Linux, see [examples/host_mcu](../host_mcu/README.md). Per-target defaults are in `sdkconfig.defaults.<target>`.
- For detailed Linux host porting instructions (Raspberry Pi / i.MX / custom SoC), refer to [esp-hosted-mcu v3.1.0 Getting Started (Linux)](https://github.com/espressif/esp-hosted-mcu/blob/v3.1.0/docs/getting-started-linux.md) and [Porting Guide](https://github.com/espressif/esp-hosted-mcu/blob/v3.1.0/docs/porting.md).
