- [中文版](README_CN.md)

# MCU Host Example (`host_mcu`)

This example runs `esp-iot-bridge` as an **SPI / SDIO host (master)** on an ESP chip, using the `esp-hosted-mcu` v3.1.0 transport (pure L2 Ethernet frames, no Wi-Fi Remote RPC).

`idf.py set-target <chip>` loads `sdkconfig.defaults.<target>` after `sdkconfig.defaults`. Covered targets: ESP32, C2, C3, C5, C6, C61, S2, S3, S31, and P4. S31 uses `idf.py --preview set-target esp32s31` and needs IDF ≥ 6.1.

The host connects over SPI full-duplex (or SDIO on ESP32-P4) to a companion ESP slave running `esp-iot-bridge` (for example `examples/wireless_nic` with **SPI LAN** or **SDIO LAN**) and obtains a WAN IP via DHCP on `SPI_WAN` / `SDIO_WAN`:

- **ESP32-P4**: Uses the `ESP32-P4-Function-EV-Board` preset (on-board ESP32-C6) with **Ethernet LAN** enabled by default (DHCPS + NAPT). Optional overlays switch to **SDIO Host WAN** (`sdkconfig.defaults.sdio`) and/or **USB TinyUSB NCM LAN** (`sdkconfig.defaults.usb`).
- **Other targets (ESP32 / C2 / C3 / C5 / C6 / C61 / S2 / S3 / S31)**: Use plain MCU SPI host defaults (`No specific PCB board`). Station, SoftAP, and Ethernet are off in the defaults; enable SoftAP on Wi-Fi targets when forwarding is needed.

## ESP-IDF Version

Requires **ESP-IDF v5.5.3 or later** (for example `release/v5.5`, `v6.0`, `v6.1`, `v6.2`). ESP-IDF v5.3 and v5.4 are **not supported**, as the bundled `esp-hosted-mcu` v3.1.0 host driver requires IDF >= 5.5 and uses `SPI_TRANS_DMA_USE_PSRAM` (introduced in IDF v5.5.3). On targets without PSRAM (such as ESP32-C3), that flag is only set when a buffer resides in external DMA memory.

ESP-IDF v6.0 and later do **not** support ESP32, ESP32-C2, or ESP32-C61. The current host driver still uses `HSPI_HOST` on ESP32 (`driver/spi_master.h` no longer exposes that alias on IDF 6). C2 and C61 have no RTC memory, so `RTC_DATA_ATTR` fails to compile. Use ESP-IDF v5.5.3 for those three chips. C3, C5, C6, S2, S3, S31, and P4 still build on IDF 6.

## Architecture

```
Internet <==Wi-Fi/ETH/4G==> [ESP Slave (e.g. ESP32-C6 / C5 / C3 / C2)]
                              (wireless_nic: SPI_LAN or SDIO_LAN + DHCPS + NAPT)
                                       |
                                 SPI FD or SDIO
                             (esp-hosted-mcu v3.1.0)
                                       |
                            [ESP Host (host_mcu)]
                              - WAN: SPI_WAN or SDIO_WAN (Host mode, DHCPC)
                              - LAN: Ethernet / USB LAN on ESP32-P4 (DHCPS + NAPT);
                                     off by default on other targets
                                       |
                               PC / Downstream Device
```

## Wiring

### Non-P4 Targets (Plain MCU SPI Host)

Pins are the `esp-hosted-mcu` v3.1.0 plain MCU host defaults (`No specific PCB board`). Slave pins are the slave's own defaults; match signal names, not GPIO numbers. Connect GND on both boards.

| Signal | ESP32 | S2 | S3 | C2/C3/C6 | C5 | C61 | S31 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| CLK | 14 | 12 | 12 | 6 | 6 | 6 | 20 |
| MOSI | 13 | 11 | 11 | 7 | 7 | 7 | 21 |
| MISO | 12 | 13 | 13 | 2 | 2 | 2 | 22 |
| CS | 15 | 10 | 10 | 10 | 10 | 10 | 23 |
| Handshake | 26 | 17 | 17 | 3 | 26 | 26 | 26 |
| Data Ready | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| Reset | 5 | 5 | 42 | 5 | 5 | 5 | 5 |

A C2/C3/C6 slave with Board = None already uses the C2/C3/C6 column. C6 SPI2 `IO_MUX` CS is GPIO 16, and C61's is GPIO 8; the files keep the v3.1.0 CS 10. S31 uses SPI2 `IO_MUX` (v3.1.0 has no S31 host row).

ESP32 MISO GPIO 12 and C3 MISO GPIO 2 are strapping pins. Keep the slave from driving them hard during reset.

Default SPI clock is **10 MHz**, mode **3**. If the coprocessor is a classic ESP32, set the host to mode **2**.

### ESP32-P4-Function-EV-Board + On-Board ESP32-C6 (P4 Default)

`sdkconfig.defaults.esp32p4` enables `CONFIG_BRIDGE_BOARD_P4_FUNC_C6=y` (26 MHz SPI by default). SPI and SDIO share the same physical PCB traces between ESP32-P4 and the on-board ESP32-C6 (select either SPI or SDIO):

| Signal (SPI / SDIO) | ESP32-P4 GPIO | ESP32-C6 GPIO |
|---------------------|---------------|---------------|
| MOSI / D0           | GPIO 14       | GPIO 20       |
| MISO / D1           | GPIO 15       | GPIO 21       |
| CLK / CLK           | GPIO 18       | GPIO 19       |
| CS / CMD            | GPIO 19       | GPIO 18       |
| Handshake / D2      | GPIO 16       | GPIO 22       |
| Data Ready / D3     | GPIO 17       | GPIO 23       |
| Slave Reset (EN)    | GPIO 54       | EN            |

These pins are PCB traces (`SD2_CLK` = GPIO 18, `SD2_CMD` = GPIO 19, `SD2_D0`–`SD2_D3` = GPIO 14–17). Header **J1** does not break them out (GPIO 18 / 19 are not on J1; GPIO 54 is on J1).

Use the on-board C6 with the table above and do not jumper GPIO 14–19. To attach an external slave, select `No specific PCB board` under `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset` and assign GPIOs that J1 actually brings out: GPIO 2–8, 20–23, 26, 27, 32, 33, 36, 46–48, 53, 54. GPIO 37 / 38 are `U0TXD` / `U0RXD`. GPIO 0, 1, and 45 are NC unless the board resistors are moved.

### ESP32-P4-Core-Board + On-Board ESP32-C6

Header pins on `ESP32-P4-Core-Board` do not include P4 GPIO 18 or GPIO 19. The on-board C6 uses GPIO 47–52 and GPIO 54, not the Function-EV-Board set GPIO 14–19. SPI and SDIO share these pins (select either). The mapping matches esp-hosted-mcu `ESP_HOSTED_P4_C6_CORE_BOARD`:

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

This tree has no Core Board preset. Select `No specific PCB board` and set the Host SPI / SDIO GPIOs and the reset GPIO from the table. GPIO 47 and GPIO 48 are in `VDD_IO_5`. For SDIO, leave `Power SDIO IO via internal LDO` enabled (LDO channel 4, the ESP32-P4 default).

## Step 1: Build and Flash the Slave (e.g. ESP32-C6)

Use `examples/wireless_nic` on ESP32-C6 (or C5 / C3 / C2):

```bash
cd ../wireless_nic
idf.py set-target esp32c6
idf.py menuconfig
```

In `menuconfig`:

- `Bridge Configuration -> Bridge Driver Configuration -> SPI/SDIO Driver Role`: **Slave (Coprocessor)**
- `Select PCB Board Preset`: **ESP32-P4-Function-EV-Board (P4 + on-board C6)** when using P4-Function-EV-Board, otherwise **No specific PCB board**
- Enable either:
  - **SPI LAN**: `Bridge Configuration -> The interface used to provide network data forwarding -> Use SPI interface`
  - **SDIO LAN**: `Bridge Configuration -> The interface used to provide network data forwarding -> Use SDIO interface`
- Turn off `Ethernet acts as WAN or LAN automatically` if Ethernet is not used (`wireless_nic` enables it by default)
- Provision the slave Wi-Fi station (Example Configuration SSID / password, or the example's web / BLE provisioning)

Build and flash the slave.

## Step 2: Build and Flash the Host (`host_mcu`)

Delete a leftover `sdkconfig` if this directory was already configured for another target. `set-target` loads `sdkconfig.defaults` and the matching `sdkconfig.defaults.<target>`.

### General Targets (e.g. ESP32-C3)

```bash
cd ../host_mcu
idf.py set-target esp32c3
idf.py build flash monitor
```

S31: `idf.py --preview set-target esp32s31`. Each target file sets **4 MB** flash (`CONFIG_ESPTOOLPY_FLASHSIZE_4MB`); adjust if your module is smaller.

### ESP32-P4 Default: SPI Host WAN + Ethernet LAN

```bash
cd ../host_mcu
idf.py set-target esp32p4
idf.py build flash monitor
```

### ESP32-P4 Variant: SDIO Host WAN + Ethernet LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio" build flash monitor
```

### ESP32-P4 Variant: SPI Host WAN + USB (TinyUSB) LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.usb" build flash monitor
```

### ESP32-P4 Variant: SDIO Host WAN + USB (TinyUSB) LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio;sdkconfig.defaults.usb" build flash monitor
```

## Expected Result

1. The host resets the slave on `CONFIG_BRIDGE_HOST_RESET_GPIO` (GPIO 54 on P4-Function-EV-Board, or the reset GPIO in the table), finishes the `esp-hosted-mcu` v3.1.0 PRIV TLV handshake (`TX_ACTIVE`), and starts DHCPC on `SPI_WAN` / `SDIO_WAN`.
2. The host obtains an IPv4 address from the slave's DHCP server.
3. On ESP32-P4, upstream DNS is synced to the Ethernet / USB LAN DHCP server; a PC connected to the Ethernet or USB port receives an IP via DHCP and accesses the Internet through ESP32-P4 -> SPI/SDIO -> Slave -> Router. On other targets, SoftAP and Ethernet stay off in the defaults until enabled.
