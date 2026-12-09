- [English Version](README.md)

# MCU Host 示例（`host_mcu`）

本示例在 ESP 芯片上以 **SPI / SDIO Host（Master）** 模式运行 `esp-iot-bridge`，传输驱动使用 `esp-hosted-mcu` v3.1.0（纯 L2 以太网帧，不走 Wi-Fi Remote RPC）。

`idf.py set-target <芯片>` 时，ESP-IDF 在 `sdkconfig.defaults` 之后自动加载 `sdkconfig.defaults.<target>`。已覆盖：ESP32、C2、C3、C5、C6、C61、S2、S3、S31、P4。S31 用 `idf.py --preview set-target esp32s31`，且需要 IDF ≥ 6.1。

Host 经 SPI 全双工（ESP32-P4 也支持 SDIO）连接一块同样跑 `esp-iot-bridge` 的从机（例如打开 **SPI LAN** 或 **SDIO LAN** 的 `examples/wireless_nic`），在 `SPI_WAN` / `SDIO_WAN` 上通过 DHCP 获取 WAN IP：

- **ESP32-P4**：默认使用 `ESP32-P4-Function-EV-Board` 预设（板载 ESP32-C6），并默认开启 **以太网 LAN**（DHCPS + NAPT）。可通过 overlay 切换到 **SDIO Host WAN**（`sdkconfig.defaults.sdio`）和/或 **USB TinyUSB NCM LAN**（`sdkconfig.defaults.usb`）。
- **其他芯片（ESP32 / C2 / C3 / C5 / C6 / C61 / S2 / S3 / S31）**：使用通用 MCU SPI Host 默认引脚（`No specific PCB board`）。defaults 里 Station、SoftAP、以太网均关闭，有 Wi-Fi 的芯片需要转发时再打开 SoftAP。

## ESP-IDF 版本

需要 **ESP-IDF v5.5.3 及以上**（如 `release/v5.5`、`v6.0`、`v6.1`、`v6.2`）。**不支持** ESP-IDF v5.3 / v5.4，因为配套的 `esp-hosted-mcu` v3.1.0 Host 驱动要求 IDF >= 5.5，且使用了 IDF v5.5.3 引入的 `SPI_TRANS_DMA_USE_PSRAM`。没有 PSRAM 的芯片（如 ESP32-C3）只有 buffer 落在片外 DMA 内存时才会置上这个 flag。

ESP-IDF v6.0 及以上**不支持 ESP32、ESP32-C2、ESP32-C61**。当前 Host 驱动在 ESP32 上仍用 `HSPI_HOST`（IDF 6 的 `driver/spi_master.h` 不再提供这个别名），C2 / C61 没有 RTC memory，`RTC_DATA_ATTR` 会直接编译失败。这三颗芯片用 ESP-IDF v5.5.3。C3、C5、C6、S2、S3、S31、P4 在 IDF 6 上仍可编译。

## 架构

```
互联网 <==Wi-Fi/ETH/4G==> [ESP 从机（如 ESP32-C6 / C5 / C3 / C2）]
                              （wireless_nic：SPI_LAN 或 SDIO_LAN + DHCPS + NAPT）
                                       |
                                 SPI FD 或 SDIO
                             （esp-hosted-mcu v3.1.0）
                                       |
                            [ESP Host（host_mcu）]
                              - WAN：SPI_WAN 或 SDIO_WAN（Host 模式，DHCPC）
                              - LAN：ESP32-P4 默认开以太网 / 可选 USB LAN（DHCPS + NAPT）；
                                     其他芯片 defaults 里关闭
                                       |
                               PC / 下游设备
```

## 接线

### 非 P4 芯片（通用 MCU SPI Host）

引脚来自 `esp-hosted-mcu` v3.1.0 的 plain MCU host（无板级预设）。从机脚是从机自己的默认值，和 Host 脚号不必相同，按信号名对接。两边共地。

| 信号 | ESP32 | S2 | S3 | C2/C3/C6 | C5 | C61 | S31 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| CLK | 14 | 12 | 12 | 6 | 6 | 6 | 20 |
| MOSI | 13 | 11 | 11 | 7 | 7 | 7 | 21 |
| MISO | 12 | 13 | 13 | 2 | 2 | 2 | 22 |
| CS | 15 | 10 | 10 | 10 | 10 | 10 | 23 |
| Handshake | 26 | 17 | 17 | 3 | 26 | 26 | 26 |
| Data Ready | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| 复位 | 5 | 5 | 42 | 5 | 5 | 5 | 5 |

C2/C3/C6 从机在 Board = None 时，默认脚和上表 C2/C3/C6 列相同。C6 的 SPI2 `IO_MUX` CS 是 GPIO 16，C61 是 GPIO 8；文件里仍用 v3.1.0 的 CS 10。S31 用 SPI2 `IO_MUX`（v3.1.0 没有 S31 专用行）。

ESP32 的 MISO GPIO 12、C3 的 MISO GPIO 2 是 strapping 脚。复位期间不要让从机强驱动。

默认 SPI 时钟 **10 MHz**，mode **3**。从机是经典 ESP32 时，Host 改成 mode **2**。

### ESP32-P4-Function-EV-Board + 板载 ESP32-C6（P4 默认配置）

`sdkconfig.defaults.esp32p4` 默认开启 `CONFIG_BRIDGE_BOARD_P4_FUNC_C6=y`（SPI 默认 26 MHz）。ESP32-P4 与板载 ESP32-C6 之间的 SPI 和 SDIO 共用同一组板内物理走线（SPI 与 SDIO 二选一）：

| 信号（SPI / SDIO） | ESP32-P4 GPIO | ESP32-C6 GPIO |
|--------------------|---------------|---------------|
| MOSI / D0          | GPIO 14       | GPIO 20       |
| MISO / D1          | GPIO 15       | GPIO 21       |
| CLK / CLK          | GPIO 18       | GPIO 19       |
| CS / CMD           | GPIO 19       | GPIO 18       |
| Handshake / D2     | GPIO 16       | GPIO 22       |
| Data Ready / D3    | GPIO 17       | GPIO 23       |
| Slave Reset (EN)   | GPIO 54       | EN            |

上表是板内走线（`SD2_CLK` = GPIO 18，`SD2_CMD` = GPIO 19，`SD2_D0`–`SD2_D3` = GPIO 14–17），**没有引到排针 J1**。GPIO 18（CLK）和 GPIO 19（CS / CMD）在排针上不存在，不能用杜邦线接出来；GPIO 54（从机复位）在 J1 上。

用板载 C6 时按上表即可，不要去跳线 GPIO 14–19。外接从机时，在 `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset` 里选 `No specific PCB board`，再把 GPIO 改成 J1 实际引出的脚：GPIO 2–8、20–23、26、27、32、33、36、46–48、53、54。GPIO 37 / 38 是 `U0TXD` / `U0RXD`。GPIO 0、1、45 默认 NC，改焊电阻后才可用。

### ESP32-P4-Core-Board + 板载 ESP32-C6

`ESP32-P4-Core-Board` 的排针没有 P4 的 GPIO 18、GPIO 19。板载 C6 走 GPIO 47–52 和 GPIO 54，不用 Function-EV-Board 的 GPIO 14–19。SPI 与 SDIO 共用这一组线（二选一），引脚与 esp-hosted-mcu 的 `ESP_HOSTED_P4_C6_CORE_BOARD` 一致：

| 信号（SPI / SDIO） | ESP32-P4 GPIO | ESP32-C6 GPIO |
|--------------------|---------------|---------------|
| MOSI / D0          | GPIO 50       | GPIO 20       |
| MISO / D1          | GPIO 49       | GPIO 21       |
| CLK / CLK          | GPIO 51       | GPIO 19       |
| CS / CMD           | GPIO 52       | GPIO 18       |
| Handshake / D2     | GPIO 48       | GPIO 22       |
| Data Ready / D3    | GPIO 47       | GPIO 23       |
| Slave Reset (EN)   | GPIO 54       | EN            |

GPIO 53 接到 C6 的 GPIO 9（boot），不是数据线。

本仓库还没有 Core Board 预设。请选 `No specific PCB board`，再按上表改 Host SPI / SDIO GPIO 和复位脚。GPIO 47、48 在 `VDD_IO_5`，SDIO 保持 `Power SDIO IO via internal LDO` 打开（LDO channel 4，ESP32-P4 默认开）。

## 步骤 1：编译并烧录从机（以 ESP32-C6 为例）

在 ESP32-C6（或 C5 / C3 / C2）上使用 `examples/wireless_nic`：

```bash
cd ../wireless_nic
idf.py set-target esp32c6
idf.py menuconfig
```

`menuconfig`：

- `Bridge Configuration -> Bridge Driver Configuration -> SPI/SDIO Driver Role`：**Slave (Coprocessor)**
- `Select PCB Board Preset`：使用 P4-Function-EV-Board 时选 **ESP32-P4-Function-EV-Board (P4 + on-board C6)**，其他场景选 **No specific PCB board**
- 二选一开启：
  - **SPI LAN**：`Bridge Configuration -> The interface used to provide network data forwarding -> Use SPI interface`
  - **SDIO LAN**：`Bridge Configuration -> The interface used to provide network data forwarding -> Use SDIO interface`
- 不使用以太网时，关掉 `Ethernet acts as WAN or LAN automatically`（`wireless_nic` 默认开着）
- 给从机 Wi-Fi Station 配网（Example Configuration 里的 SSID / 密码，或该示例自己的网页 / BLE 配网）

编译并烧录从机。

## 步骤 2：编译并烧录 Host（`host_mcu`）

这个目录如果已经为别的芯片生成过 `sdkconfig`，先删掉。`set-target` 会加载 `sdkconfig.defaults` 和对应的 `sdkconfig.defaults.<target>`。

### 通用芯片（以 ESP32-C3 为例）

```bash
cd ../host_mcu
idf.py set-target esp32c3
idf.py build flash monitor
```

S31：`idf.py --preview set-target esp32s31`。各文件按 **4 MB** Flash 写了 `CONFIG_ESPTOOLPY_FLASHSIZE_4MB`，模组更小就改这项。

### ESP32-P4 默认：SPI Host WAN + 以太网 LAN

```bash
cd ../host_mcu
idf.py set-target esp32p4
idf.py build flash monitor
```

### ESP32-P4 变体：SDIO Host WAN + 以太网 LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio" build flash monitor
```

### ESP32-P4 变体：SPI Host WAN + USB（TinyUSB）LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.usb" build flash monitor
```

### ESP32-P4 变体：SDIO Host WAN + USB（TinyUSB）LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio;sdkconfig.defaults.usb" build flash monitor
```

## 预期现象

1. Host 通过 `CONFIG_BRIDGE_HOST_RESET_GPIO`（P4-Function-EV-Board 上为 GPIO 54，或其他芯片表中的复位脚）复位从机，完成 `esp-hosted-mcu` v3.1.0 的 PRIV TLV 握手（`TX_ACTIVE`），并在 `SPI_WAN` / `SDIO_WAN` 上启动 DHCPC。
2. Host 从从机的 DHCP Server 拿到 IPv4 地址。
3. ESP32-P4 会把上游 DNS 同步到本机以太网 / USB LAN 的 DHCP Server；接到以太网口或 USB 口的 PC 通过 DHCP 拿到 IP，经 ESP32-P4 -> SPI/SDIO -> 从机 -> 路由器访问互联网。其他芯片 defaults 没有打开 SoftAP 或以太网，需按需开启转发。
