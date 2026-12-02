- [English Version](README.md)

# ESP32-P4 IoT Bridge 示例（`p4_bridge`）

本示例在 **ESP32-P4** 上以 **SPI / SDIO Host（Master）** 模式运行 `esp-iot-bridge`，传输驱动使用 `esp-hosted-mcu` v3.1.0（纯 L2 以太网帧，不走 Wi-Fi Remote RPC）。

ESP32-P4 连接一块同样运行 `esp-iot-bridge` 的配套 ESP 从机（如 ESP32-C6 / ESP32-C5 / ESP32-S3 / ESP32-C3，例如开启 `SPI_LAN` 或 `SDIO_LAN` 的 `examples/wireless_nic`），经 SPI 或 SDIO 通过 DHCP 获取 WAN IP，再经 **以太网 LAN** 和/或 **USB（TinyUSB）LAN** 把上网能力转发给下游设备，并在 LAN 侧提供 DHCP Server 与 NAPT。

## ESP-IDF 版本要求

- **ESP32-P4（`p4_bridge`）**：需要 **ESP-IDF v5.5.3 及以上版本**（如 `release/v5.5`、`v6.0`、`v6.1`、`v6.2`）。**不支持** ESP-IDF v5.3 / v5.4，因为配套的 `esp-hosted-mcu` v3.1.0 Host 驱动要求 IDF >= 5.5，且默认 SPI Host 传输使用了 IDF v5.5.3 引入的 `SPI_TRANS_DMA_USE_PSRAM`。

## 架构

```
互联网 <==Wi-Fi/ETH/4G==> [ESP 从机（如 ESP32-C6）]
                              （wireless_nic：SPI_LAN 或 SDIO_LAN + DHCPS + NAPT）
                                       |
                                 SPI FD 或 SDIO
                             （esp-hosted-mcu v3.1.0）
                                       |
                            [ESP32-P4（p4_bridge）]
                              - WAN：SPI_WAN 或 SDIO_WAN（Host 模式，DHCPC）
                              - LAN：以太网 LAN 和/或 USB LAN（DHCPS + NAPT）
                                       |
                               PC / 下游设备
```

## 硬件连接（ESP32-P4-Function-EV-Board + 板载 ESP32-C6）

在 `ESP32-P4-Function-EV-Board` 上，ESP32-P4 与板载 ESP32-C6 之间的 SPI 和 SDIO 共用同一组物理引脚（SPI 与 SDIO 二选一）：

| 信号（SPI / SDIO） | ESP32-P4 GPIO | ESP32-C6 GPIO |
|--------------------|---------------|---------------|
| MOSI / D0          | GPIO 14       | GPIO 20       |
| MISO / D1          | GPIO 15       | GPIO 21       |
| CLK / CLK          | GPIO 18       | GPIO 19       |
| CS / CMD           | GPIO 19       | GPIO 18       |
| Handshake / D2     | GPIO 16       | GPIO 22       |
| Data Ready / D3    | GPIO 17       | GPIO 23       |
| Slave Reset (EN)   | GPIO 54       | EN            |

上表是 ESP32-P4 与板载 ESP32-C6 之间的板内走线（`SD2_CLK` = GPIO 18，`SD2_CMD` = GPIO 19，`SD2_D0`–`SD2_D3` = GPIO 14–17），**没有引到排针 J1**。GPIO 18（CLK）和 GPIO 19（CS / CMD）在排针上不存在，不能用杜邦线接出来。GPIO 54（从机复位）在 J1 上。

用板载 C6 时按上表即可，不要去跳线 GPIO 14–19。外接从机时，在 `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset` 里选 `No specific PCB board`，再把 GPIO 改成 J1 实际引出的脚：GPIO 2–8、20–23、26、27、32、33、36、46–48、53、54。GPIO 37 / 38 是 `U0TXD` / `U0RXD`。GPIO 0、1、45 默认 NC，改焊电阻后才可用。

## 硬件连接（ESP32-P4-Core-Board + 板载 ESP32-C6）

`ESP32-P4-Core-Board` 的排针没有 P4 的 GPIO 18、GPIO 19。板载 C6 走 GPIO 47–52 和 GPIO 54，不用 Function-EV-Board 的 GPIO 14–19。SPI 与 SDIO 共用这一组线（二选一）。引脚与 esp-hosted-mcu 的 `ESP_HOSTED_P4_C6_CORE_BOARD` 一致。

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

本仓库还没有 Core Board 预设。`ESP32-P4-Function-EV-Board` 预设仍是 P4 GPIO 14–19，这块板不能用。请选 `No specific PCB board`，再按上表改 Host SPI / SDIO GPIO 和复位脚。GPIO 47、48 在 `VDD_IO_5`，SDIO 保持 `Power SDIO IO via internal LDO` 打开（LDO channel 4，ESP32-P4 默认开）。

## 步骤 1：编译并烧录从机（以 ESP32-C6 为例）

在 ESP32-C6 上使用 `examples/wireless_nic`：

```bash
cd ../wireless_nic
idf.py set-target esp32c6
idf.py menuconfig
```

在 `menuconfig` 中配置：

- `Bridge Configuration -> Bridge Driver Configuration -> SPI/SDIO Driver Role`：**Slave (Coprocessor)**
- `Bridge Configuration -> Bridge Driver Configuration -> Select PCB Board Preset`：**ESP32-P4-Function-EV-Board (P4 + on-board C6)**（使用 P4-Function-EV-Board 时）
- 二选一开启：
  - **SPI LAN**：`Bridge Configuration -> The interface used to provide network data forwarding -> Use SPI interface`
  - **SDIO LAN**：`Bridge Configuration -> The interface used to provide network data forwarding -> Use SDIO interface`
- 配置上游 WAN（例如在 `Example Configuration` 中填写 Wi-Fi Station 的 SSID / 密码，或使用网页 / BLE 配网）。

编译并烧录到 ESP32-C6。

## 步骤 2：编译并烧录 ESP32-P4（`p4_bridge`）

### 默认：SPI Host WAN + 以太网 LAN

```bash
idf.py set-target esp32p4
idf.py build flash monitor
```

### 变体：SDIO Host WAN + 以太网 LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio" build flash monitor
```

### 变体：SPI Host WAN + USB（TinyUSB）LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.usb" build flash monitor
```

### 变体：SDIO Host WAN + USB（TinyUSB）LAN

```bash
idf.py set-target esp32p4
idf.py -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.sdio;sdkconfig.defaults.usb" build flash monitor
```

## 预期现象

1. ESP32-P4 通过 `CONFIG_BRIDGE_HOST_RESET_GPIO`（P4-Function-EV-Board 上为 GPIO 54）复位从机，完成 `esp-hosted-mcu` v3.1.0 的 PRIV TLV 握手（`TX_ACTIVE`），并在 `SPI_WAN` / `SDIO_WAN` 上启动 DHCPC。
2. ESP32-P4 从从机的 DHCP Server 拿到 IPv4 地址，并把上游 DNS 同步到本机以太网 / USB LAN 的 DHCP Server。
3. 接到 ESP32-P4 以太网口或 USB 口的 PC 通过 DHCP 拿到 IP，经 ESP32-P4 -> SPI/SDIO -> ESP32-C6 -> 路由器访问互联网。
