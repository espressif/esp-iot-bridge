- [中文版](README_CN.md)

# ESP32-P4 IoT Bridge Example (`p4_bridge`)

This example runs `esp-iot-bridge` on **ESP32-P4** in **SPI / SDIO Host (Master)** mode using the `esp-hosted-mcu` v3.1.0 transport driver (pure L2 Ethernet frames, no Wi-Fi Remote RPC).

ESP32-P4 connects to a companion ESP slave (such as ESP32-C6 / ESP32-C5 / ESP32-S3 / ESP32-C3) running `esp-iot-bridge` (for example `examples/wireless_nic` with `SPI_LAN` or `SDIO_LAN` enabled), obtains a WAN IP via DHCP over SPI or SDIO, and forwards Internet connectivity to downstream devices via **Ethernet LAN** and/or **USB (TinyUSB) LAN** with DHCP server and NAPT.

## ESP-IDF Version Requirement

- **ESP32-P4 (`p4_bridge`)**: requires **ESP-IDF v5.5.3 or later** (e.g., `release/v5.5`, `v6.0`, `v6.1`, `v6.2`). ESP-IDF v5.3 and v5.4 are **not supported**, as the bundled `esp-hosted-mcu` v3.1.0 host driver requires IDF >= 5.5 and the default SPI host transport uses `SPI_TRANS_DMA_USE_PSRAM` (introduced in IDF v5.5.3).

## Architecture

```
Internet <==Wi-Fi/ETH/4G==> [ESP Slave (e.g. ESP32-C6)]
                              (wireless_nic: SPI_LAN or SDIO_LAN + DHCPS + NAPT)
                                       |
                                 SPI FD or SDIO
                             (esp-hosted-mcu v3.1.0)
                                       |
                            [ESP32-P4 (p4_bridge)]
                              - WAN: SPI_WAN or SDIO_WAN (Host mode, DHCPC)
                              - LAN: Ethernet LAN and/or USB LAN (DHCPS + NAPT)
                                       |
                               PC / Downstream Device
```

## Hardware Setup (ESP32-P4-Function-EV-Board + On-Board ESP32-C6)

On `ESP32-P4-Function-EV-Board`, SPI and SDIO share the same physical pins between ESP32-P4 and the on-board ESP32-C6 (select either SPI or SDIO):

| Signal (SPI / SDIO) | ESP32-P4 GPIO | ESP32-C6 GPIO |
|---------------------|---------------|---------------|
| MOSI / D0           | GPIO 14       | GPIO 20       |
| MISO / D1           | GPIO 15       | GPIO 21       |
| CLK / CLK           | GPIO 18       | GPIO 19       |
| CS / CMD            | GPIO 19       | GPIO 18       |
| Handshake / D2      | GPIO 16       | GPIO 22       |
| Data Ready / D3     | GPIO 17       | GPIO 23       |
| Slave Reset (EN)    | GPIO 54       | EN            |

These pins are PCB traces between ESP32-P4 and the on-board ESP32-C6 (`SD2_CLK` = GPIO 18, `SD2_CMD` = GPIO 19, `SD2_D0`–`SD2_D3` = GPIO 14–17). Header **J1** does not break them out. GPIO 18 (CLK) and GPIO 19 (CS / CMD) are not on the pin header, so they cannot be wired with jumper wires. GPIO 54 (slave reset) is on J1.

Use the on-board C6 with the table above and do not jumper GPIO 14–19. To attach an external slave, select `No specific PCB board` under `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset` and assign GPIOs that J1 actually brings out: GPIO 2–8, 20–23, 26, 27, 32, 33, 36, 46–48, 53, 54. GPIO 37 / 38 are `U0TXD` / `U0RXD`. GPIO 0, 1, and 45 are NC unless the board resistors are moved.

## Hardware Setup (ESP32-P4-Core-Board + On-Board ESP32-C6)

Header pins on `ESP32-P4-Core-Board` do not include P4 GPIO 18 or GPIO 19. The on-board C6 uses GPIO 47–52 and GPIO 54, not the Function-EV-Board set GPIO 14–19. SPI and SDIO share these pins (select either). The mapping matches esp-hosted-mcu `ESP_HOSTED_P4_C6_CORE_BOARD`.

| Signal (SPI / SDIO) | ESP32-P4 GPIO | ESP32-C6 GPIO |
|---------------------|---------------|---------------|
| MOSI / D0           | GPIO 50       | GPIO 20       |
| MISO / D1           | GPIO 49       | GPIO 21       |
| CLK / CLK           | GPIO 51       | GPIO 19       |
| CS / CMD            | GPIO 52       | GPIO 18       |
| Handshake / D2      | GPIO 48       | GPIO 22       |
| Data Ready / D3     | GPIO 47       | GPIO 23       |
| Slave Reset (EN)    | GPIO 54       | EN            |

GPIO 53 is wired to C6 GPIO 9 (boot). It is not a data line.

This tree has no Core Board preset. The `ESP32-P4-Function-EV-Board` preset still uses P4 GPIO 14–19 and does not match this board. Select `No specific PCB board` and set the Host SPI / SDIO GPIOs and the reset GPIO from the table. GPIO 47 and GPIO 48 are in `VDD_IO_5`. For SDIO, leave `Power SDIO IO via internal LDO` enabled (LDO channel 4, the ESP32-P4 default).

## Step 1: Build and Flash the Slave (e.g. ESP32-C6)

Use `examples/wireless_nic` on ESP32-C6:

```bash
cd ../wireless_nic
idf.py set-target esp32c6
idf.py menuconfig
```

Configure in `menuconfig`:
- `Bridge Configuration -> Bridge Driver Configuration -> SPI/SDIO Driver Role`: **Slave (Coprocessor)**
- `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset`: **ESP32-P4-Function-EV-Board (P4 + on-board C6)** (if using P4-Function-EV-Board)
- Enable either:
  - **SPI LAN**: `Bridge Configuration -> The interface used to provide network data forwarding -> Use SPI interface`
  - **SDIO LAN**: `Bridge Configuration -> The interface used to provide network data forwarding -> Use SDIO interface`
- Configure upstream WAN (e.g., Wi-Fi Station SSID/Password in `Example Configuration` or web/BLE provisioning).

Build and flash to ESP32-C6.

## Step 2: Build and Flash ESP32-P4 (`p4_bridge`)

### Default: SPI Host WAN + Ethernet LAN

```bash
idf.py set-target esp32p4
idf.py build flash monitor
```

### Variant: SDIO Host WAN + Ethernet LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio" build flash monitor
```

### Variant: SPI Host WAN + USB (TinyUSB) LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.usb" build flash monitor
```

### Variant: SDIO Host WAN + USB (TinyUSB) LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio;sdkconfig.defaults.usb" build flash monitor
```

## Expected Behavior

1. ESP32-P4 resets the slave over `CONFIG_BRIDGE_HOST_RESET_GPIO` (GPIO 54 on P4-Function-EV-Board), completes the `esp-hosted-mcu` v3.1.0 PRIV TLV handshake (`TX_ACTIVE`), and starts DHCPC on `SPI_WAN` / `SDIO_WAN`.
2. ESP32-P4 obtains an IPv4 address from the slave's DHCP server and syncs upstream DNS to its Ethernet / USB LAN DHCP server.
3. A PC connected to ESP32-P4's Ethernet port or USB port receives an IP via DHCP and accesses the Internet through ESP32-P4 -> SPI/SDIO -> ESP32-C6 -> Router.
