# ChangeLog

## v1.2.0-dev - 2026.12.22

### Supported ESP-IDF Version

- Add v6.0 ([4539083](https://github.com/espressif/esp-iot-bridge/commit/453908342ae25aa2885d8a8cc6d9f84a0bac2012)), v6.1 ([a9d5d92](https://github.com/espressif/esp-iot-bridge/commit/a9d5d924a449d38aa5130b7c5a31ffe769071a2e)) and v6.2 ([eb425a6](https://github.com/espressif/esp-iot-bridge/commit/eb425a6fa1f6b3c2d39cbfd36d7b4d268e5076cd)), and remove support for ESP-IDF v5.2 that is no longer maintained ([eb425a6](https://github.com/espressif/esp-iot-bridge/commit/eb425a6fa1f6b3c2d39cbfd36d7b4d268e5076cd))

### Supported Socs

- ESP32-S31 ([edc4a91](https://github.com/espressif/esp-iot-bridge/commit/edc4a91d7e6d6af845599c3ce2712f2a1c94622a))
- ESP32-P4 (SPI/SDIO MCU Host, Ethernet, USB TinyUSB)

### Breaking Change

- **LAN Subnet Pool & IP Validation**: `esp_bridge_netif_set_net_segment_ip_prefix()` and custom DHCP server subnets in `esp_bridge_create_netif()` now **only accept subnets strictly within RFC 1918 private blocks** (`10.0.0.0/8`, `172.16.0.0/12`, `192.168.0.0/16`); previously accepted non-RFC 1918 ranges such as **`100.64.0.0/10` (CGNAT)**, **`198.18.0.0/15` (Benchmark)**, and public IPv4 prefixes are now rejected. `esp_bridge_netif_set_ip_info()` and `esp_bridge_create_netif()` also **reject subnet network and broadcast addresses** (e.g. `192.168.5.0/24`, `192.168.5.255/24`) for DHCP server netifs. **Important: When the configured LAN subnet pool is exhausted (including when a wider WAN netmask covers the entire pool), allocation fails and does NOT fall back to another RFC 1918 block (`esp_bridge_create_netif()` returns `NULL`; `esp_bridge_create_softap_netif()` logs an error and keeps its default IP). Existing invalid or malformed prefixes in NVS log a warning on the first read per boot and fall back to `192.168.0.0/24` without erasing the NVS key.**
- **SPI / SDIO Transport Driver (`esp-hosted-mcu` v3.1.0 vs Legacy)**: Added the `esp-hosted-mcu` v3.1.0 SPI/SDIO transport driver (supporting both Slave and MCU Host roles) and set it as the Kconfig default (`CONFIG_BRIDGE_DRIVER_V3_1=y`). The original `esp-hosted-fg` slave driver is retained and selectable via Kconfig (`Bridge Configuration -> Bridge Driver Configuration -> SPI/SDIO Driver Version -> Legacy`, `CONFIG_BRIDGE_DRIVER_LEGACY=y`). **Important: The new v3.1.0 driver and the legacy driver are NOT compatible. If you upgrade to the new driver, both the Slave and the Host (Host MCU or Linux Host) MUST upgrade their drivers together. If you only want to upgrade `iot_bridge` while keeping the old driver, select `CONFIG_BRIDGE_DRIVER_LEGACY=y` in menuconfig (and use `examples/linux_host_driver/legacy` for Linux hosts).**

### Feature

- feat(drivers): Add `esp-hosted-mcu` v3.1.0 SPI/SDIO transport driver (Slave and MCU Host roles) while keeping the legacy SPI/SDIO slave driver selectable via Kconfig (`CONFIG_BRIDGE_DRIVER_V3_1` default, `CONFIG_BRIDGE_DRIVER_LEGACY` optional)
- feat(Kconfig): Add route priority options for the Wi-Fi station, Ethernet, SPI and SDIO external netifs ([5e16a8a](https://github.com/espressif/esp-iot-bridge/commit/5e16a8a9d49974cf39f7ba96d2db3ad8c0e41aa4))
- feat(bridge_common): With `CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF` (implied by `CONFIG_BRIDGE_ENABLE`), the DNS of the data forwarding netifs follows the current default netif when multiple external netifs are used, and is re-synchronized on link up/down of the external netifs ([5e16a8a](https://github.com/espressif/esp-iot-bridge/commit/5e16a8a9d49974cf39f7ba96d2db3ad8c0e41aa4))
- feat(wifi_prov_mgr, web_server): Update the components to adapt to ESP-IDF v6.0 ([b943409](https://github.com/espressif/esp-iot-bridge/commit/b9434097ec4eb22fa5bd967e4cf7298d1d7fd5c9))

### Bugfix

- fix(bridge_common): Clamp LAN subnet allocation pools in `esp_bridge_netif_get_network_segment_info()` to the enclosing RFC 1918 block so prefixes such as `192.168.0.0/24` and `10.0.0.0/24` cannot spill into public IPv4 space, validate NVS-loaded prefixes and custom LAN DHCP server subnets, and log SoftAP allocation failures
- fix(napt): Keep NAPT enabled on all data forwarding netifs when several are used at the same time
- fix(bridge_spi, bridge_sdio, bridge_common): Trigger subnet conflict migration on SPI/SDIO WAN `GOT_IP`, initialize `conflict_check` to `true` on netif list add, and fix NVS fallback overwrite
- fix(bridge_usb): Defer USB CDC-NCM/ECM link-down/up notifications onto the TinyUSB task with a 500 ms interval and derive a distinct locally-administered unicast MAC for the USB host descriptor
- fix(bridge_wifi): Use the DNS of the default netif instead of a fixed external netif when the SoftAP starts ([5e16a8a](https://github.com/espressif/esp-iot-bridge/commit/5e16a8a9d49974cf39f7ba96d2db3ad8c0e41aa4))
- fix(bridge_common): Do not block the lwIP thread when posting the DNS update event ([5e16a8a](https://github.com/espressif/esp-iot-bridge/commit/5e16a8a9d49974cf39f7ba96d2db3ad8c0e41aa4))
- fix: Reject /31 subnet mask in net segment prefix validation, and stop dhcps before restoring the old IP info if dhcps_start fails ([27da3ea](https://github.com/espressif/esp-iot-bridge/commit/27da3ea197bca11a909dbd858381e95da0cc4fc8))
- fix: Fixed `esp_bridge_netif_set_net_segment_ip_prefix()` rejecting valid single-segment network prefixes (e.g. 10.10.123.0/24) and added error logs when prefix validation fails ([68ed75b](https://github.com/espressif/esp-iot-bridge/commit/68ed75b2df4d6d7f1b7075f7b520e3010fb4e26c))
- fix: Enforce LF line endings for patch files on Windows ([9d5574a](https://github.com/espressif/esp-iot-bridge/commit/9d5574acb6346038e9ebc686114bb7d7131a13dc))

### Examples

- Add `examples/host_mcu` example: ESP MCU SPI/SDIO host with per-target `sdkconfig.defaults.<target>` (ESP32, C2, C3, C5, C6, C61, S2, S3, S31, and ESP32-P4 with Function-EV-Board preset, Ethernet/USB LAN, and SDIO/USB overlays)
- Update `examples/linux_host_driver` Linux host driver to `esp-hosted-mcu` v3.1.0 and retain the legacy Linux host driver under `examples/linux_host_driver/legacy`
- Rename `examples/spi_and_sdio_host` to `examples/linux_host_driver`

### Chore

- doc: Align bridge docs and API comments ([94340ae](https://github.com/espressif/esp-iot-bridge/commit/94340aefddf5646912ca0a7ca372a6ba460a0263))

## v1.1.0 - 2026.06.22

### Breaking Change

- **SPI / SDIO bridge netif**: `esp_bridge_config.h` removes the compile-time `NUM_DEFINED_MACROS` guard and the legacy `BRIDGE_EXTERNAL_NETIF_*` enum; introduces `esp_bridge_netif_type_t` (`IOT_BRIDGE_NETIF_WAN` / `IOT_BRIDGE_NETIF_LAN`). Netif `if_key` values change from `SPI_DEF` / `SDIO_DEF` to **`SPI_LAN` / `SDIO_LAN`** (data forwarding / DHCPS) and **`SPI_WAN` / `SDIO_WAN`** (external / DHCP client). Code or scripts that look up netifs by the old keys must be updated ([98b3309](https://github.com/espressif/esp-iot-bridge/commit/98b33095fed681ffeeb6b3b84484eb9f33ed6816))
- **Kconfig**: SPI and SDIO external vs data-forwarding options are mutually exclusive via `depends on` (replacing long in-menu warnings only); Ethernet external option label/help text shortened (behavior unchanged) ([98b3309](https://github.com/espressif/esp-iot-bridge/commit/98b33095fed681ffeeb6b3b84484eb9f33ed6816))

### Feature

- feat(drivers): Add ESP32-C5 support for SDIO bridge netif ([4245e9b](https://github.com/espressif/esp-iot-bridge/commit/4245e9bd75dbb08488ab2d3b5b4d1d43f3cfbd7b))
- feat(napt): Add Kconfig `BRIDGE_IP_NAPT_TIMEOUT_MS_UDP` (default 2000 ms) and expose `IP_NAPT_TIMEOUT_MS_UDP` through `esp_bridge_lwip_hook.h` for UDP NAPT entry lifetime tuning ([d041df7](https://github.com/espressif/esp-iot-bridge/commit/d041df754a404eb026ed5598b91aaab8a29c0406))
- feat(napt): Enable NAPT via `esp_netif_napt_enable()` on Wi-Fi SoftAP, Ethernet, SDIO, SPI, and USB data-forwarding netifs (replacing direct `ip_napt_enable()` calls); guard with `CONFIG_LWIP_IPV4_NAPT`; drop unused `lwip/lwip_napt.h` includes ([e88295f](https://github.com/espressif/esp-iot-bridge/commit/e88295fc772809eddaf8b564f0d1bf1a5aca10db))
- feat(drivers): Add ESP32-C5 support for SPI bridge handshake GPIO default and HCI UART baudrate Kconfig ([4e8b40b](https://github.com/espressif/esp-iot-bridge/commit/4e8b40b0522ea6aecdb9bc884f2a888f67c1be13))
- feat: Add `esp_bridge_get_*_netif()` APIs ([6ce4c73](https://github.com/espressif/esp-iot-bridge/commit/6ce4c73376b2cfba8ef438a4cdbc2c99f78525cd))
- feat(bridge_spi, bridge_sdio): When both Kconfig options are enabled, create **both** data-forwarding and external SPI/SDIO netifs; add `esp_bridge_spi_set_netif_type` / `esp_bridge_sdio_set_netif_type` (in `esp_bridge.h`) to select the active path ([98b3309](https://github.com/espressif/esp-iot-bridge/commit/98b33095fed681ffeeb6b3b84484eb9f33ed6816))
- feat(bridge_common): DNS update path uses `BRIDGE_EVENT` and lwIP `netif` via `esp_netif_get_handle_from_netif_impl`, removing hard-coded external ifkeys for DHCP DNS sync ([c5a9742](https://github.com/espressif/esp-iot-bridge/commit/c5a9742d132d175f7a9c81a60732cb3fe43d0408))
- feat: Add api to update netif changed cb ([9af64aa](https://github.com/espressif/esp-iot-bridge/commit/9af64aa70599ce2acbdf33e9d926813c3861f5c3))
- feat: Support user to customize ip segment ([7aa26d6](https://github.com/espressif/esp-iot-bridge/commit/7aa26d6fbcf5e6419a2730f562a7804ea62b9323))([d51e559](https://github.com/espressif/esp-iot-bridge/commit/d51e5593a63930c9babce066bdf312c156470792))
- feat: set BRIDGE_WIFI_PMF_DISABLE default to n ([5803a16](https://github.com/espressif/esp-iot-bridge/commit/5803a16f3e21b21507f45cdd0037c5c1664eacc6))
- feat(bridge_eth): support configurable MAC address for SPI Ethernet ([bd9aa48](https://github.com/espressif/esp-iot-bridge/commit/bd9aa480f64c8504323d00a7510392e1d8b6d4f2))

### Bugfix

- refactor: Improve user callback API for DHCP change ([c5a9742](https://github.com/espressif/esp-iot-bridge/commit/c5a9742d132d175f7a9c81a60732cb3fe43d0408))
- fix: re-disable PMF after esp_wifi_set_config if BRIDGE_WIFI_PMF_DISABLE is set ([687e476](https://github.com/espressif/esp-iot-bridge/commit/687e4765a383a16041cb5aa5248f0d1c62130693))
- fix: windows compilation issues in patch_utils.cmake ([e2df506](https://github.com/espressif/esp-iot-bridge/commit/e2df50687453396b3e647afbdf8b5cc1c0217044))

## v1.0.2 - 2025.10.22

### Feature

- Refactored the implementation logic of esp_bridge_netif_network_segment_conflict_update API when the input parameter is NULL ([6d1389e](https://github.com/espressif/esp-iot-bridge/commit/6d1389e5b96401f390f98a5717e731c16ae95ccf))
- Add support for ESP-IDF v5.5, and remove support for ESP-IDF v5.0 that is no longer maintained ([7071eb3](https://github.com/espressif/esp-iot-bridge/commit/7071eb3f0cd5775c8a1ad99d01ebc8f3bfbe77c2))
- Support dynamic configuration of network interface conflict checks ([14cc028](https://github.com/espressif/esp-iot-bridge/commit/14cc028125aa1c0f0f5d3add101d9419a2239064))

### Bugfix

- fix: It fails to forward the data when the netmask of the external netif is not 255.255.255.0 ([8f8dca9](https://github.com/espressif/esp-iot-bridge/commit/8f8dca96bc5e7d7ce1dc413b874d64e93e657a6b))
- fix: reset data forwarding netif after dns info update ([71adf58](https://github.com/espressif/esp-iot-bridge/commit/71adf58a79031dceb2d542260e8865346a3a94bf))

### Chore

- Replace generic IP_EVENT_STA_GOT_IP/LOST_IP with interface-specific events in bridge_spi.c and bridge_sdio.c ([b2952ad](https://github.com/espressif/esp-iot-bridge/commit/b2952adae83f1de9aecfae0b5fb44769da2cadc1))
- Optimize patch applying workflow ([7c69d9d](https://github.com/espressif/esp-iot-bridge/commit/7c69d9d4d6be1687fd00629f5c2bc181b8f8b92a))

### Examples

- Add Ethernet wireless NIC iperf test case ([ff58337](https://github.com/espressif/esp-iot-bridge/commit/ff58337e5914464d937c467fc8f5a5a9cd1e97a9))

## v1.0.1 - 2025.4.17

### Supported Socs

- ESP32-C61 ([bb5e179](https://github.com/espressif/esp-iot-bridge/commit/bb5e179672958eb4e59b4439f9cd04a2bf3c778b))

## v1.0.0 - 2025.4.15

### Breaking Change:

- Starting from iot_bridge v1.0.0, USB functionality requires ESP-IDF v5.1.4 or later. For systems using ESP-IDF versions between 5.0 and 5.1.3:
    - Recommended solution: Upgrade ESP-IDF to ≥v5.1.4
    - Legacy solution: Downgrade iot_bridge to v0.11.9 (The current latest version of esp_tinyusb does not support RNDIS. To use RNDIS functionality, you must select this specific implementation.)
        ```yml
        espressif/iot_bridge:
            version: "0.11.9"
        usb_device:
            path: components/usb/usb_device
            git: https://github.com/espressif/esp-iot-bridge.git
            rules:
            - if: "target in [esp32s2, esp32s3]"
            - if: "idf_version < 5.1.4"
        ```

    | Component Version | ESP-IDF Version | USB Support | RNDIS Support | Required Action |
    |-------------------|-----------------|-------------|---------------|-----------------|
    | **iot_bridge ≥1.0.0** | **ESP-IDF ≥5.1.4** | ✅ Full support | ❌ Not supported | Use modern USB stack |
    | **iot_bridge ≥1.0.0** | **ESP-IDF 5.0-5.1.3** | ❌ Not supported | ❌ Not supported | Upgrade IDF **or** see legacy solution ↓ |
    | **iot_bridge 0.11.9** | **ESP-IDF 5.0+** | ✅ Full support | ✅ Supported (ESP-IDF 5.0-5.1.3) | <pre>espressif/iot_bridge:<br>  version: "0.11.9"<br>usb_device:<br>  path: components/usb/usb_device<br>  git: https://github.com/espressif/esp-iot-bridge.git<br>  rules:<br>  - if: "target in [esp32s2, esp32s3]"<br>  - if: "idf_version < 5.1.4"</pre> |

### Feature

- feat: add host driver action debug log ([dc62187](https://github.com/espressif/esp-iot-bridge/commit/dc62187271cf295dc791f2070ec1304661fc3c38))
- feat: add host driver data debug log ([973a81d](https://github.com/espressif/esp-iot-bridge/commit/973a81de900c21743b153a1defb4027fc7aa528f))

### Bugfix

- fix: Adapt to ESP-IDF updates related to UART and Ethernet ([669edaf](https://github.com/espressif/esp-iot-bridge/commit/669edaf9962beb4cbc42da7b1ece05ef081b272d))
- fix: update usb_device's dependencies to fix IDF5.0 compilation error ([2f0f5d2](https://github.com/espressif/esp-iot-bridge/commit/2f0f5d245617126eb3a715c06dc4146f018f35fc))

### Chore

- Make usb_device a dependency of the iot_bridge component ([8ce55ae](https://github.com/espressif/esp-iot-bridge/commit/8ce55ae077a794977c200cec3b470b0d48bc9bcd))

### Patch

- Add IP_NAPT_ADD_FAILED_HOOK for monitoring napt status ([9c744cf](https://github.com/espressif/esp-iot-bridge/commit/9c744cfe91a3c9fe7ce160cd8ae17bbc973c3d1b))

## v0.11.9 - 2024.8.6

### Feature

- Support ESP32-C5 for esp-iot-bridge ([b2f0a28](https://github.com/espressif/esp-iot-bridge/commit/b2f0a28adc8b6a41e46a0dd18ab7f0d97bfeae92))

## v0.11.8 - 2024.7.1

### Feature

- feat: Add napt table clear ([5cf256c](https://github.com/espressif/esp-iot-bridge/commit/5cf256ceb9c7d9ee6796680011127f76d13c647f))
    - To ensure the fix works, please use the latest branch of IDF v5.x
- feat: Add some NAPT configurations for iot_bridge ([6417238](https://github.com/espressif/esp-iot-bridge/commit/6417238041dd3271db75d1fdb93d01d9117bf759))

### Bugfix

- fix: it causes infinite loop when set IP info of the netif if the netif is not the first one in the list ([ef320fa](https://github.com/espressif/esp-iot-bridge/commit/ef320fac8477cfd438b228a8aa416b0a0a088068))

## v0.11.7 - 2024.6.7

### Feature

- Support USB_BTH Class(Currently supported only in IDF versions tag 5.0 to 5.1.3) ([16772da](https://github.com/espressif/esp-iot-bridge/commit/16772da1117ee676da8f2dc0a98dbae6c274e61e))

### Bugfix

- fix(bridge_common): add null check for data_forwarding_netif when DNS info update ([e538c1a](https://github.com/espressif/esp-iot-bridge/commit/e538c1ac4ae562cec324173852898883a2b5e020))

## v0.11.6 - 2024.6.5

### Bugfix

- fix: Update if_key used to get ethernet netif ([8be4cee](https://github.com/espressif/esp-iot-bridge/commit/8be4cee48a4cf5e693f66ed94c9b8834861a2b76))

## v0.11.5 - 2024.6.3

### Feature

- Support ESP-IDF release/v5.2 & release/v5.3 ([a5a1ae56](https://github.com/espressif/esp-iot-bridge/commit/a5a1ae564853087bb8cf74d3635e892246c538ed))
- Add parameter in esp_bridge_netif_set_ip_info to check IP segment conflict. ([7212dc5](https://github.com/espressif/esp-iot-bridge/commit/7212dc50d3a6916bdf0b3e6334b88ee730975c35))
- Do not stop DHCP Server if ip info is identical when set SoftAP ip. ([a2d9498](https://github.com/espressif/esp-iot-bridge/commit/a2d94988cea07d69eb513c0a45693aea4c039e09))

### Bugfix

- fix(lwip/dhcp_server): Bind dhcps netif to avoid handling the dhcp packet from other netif ([bf4a5052](https://github.com/espressif/esp-iot-bridge/commit/bf4a50520f4111df52362b2a0a1dc3875cf6eb0f))
- Fix phone disconnected from SoftAP when provisioning wifi. ([f73f0d6](https://github.com/espressif/esp-iot-bridge/commit/f73f0d68afb99a6bf11d89423368076fb3f34d41))
- Add DHCP patch to update the DNS information of the dataforwarding netif when the DNS changes in the station. ([f73f0d6](https://github.com/espressif/esp-iot-bridge/commit/f73f0d68afb99a6bf11d89423368076fb3f34d41))

### Chore

- Remove macro definition from iot_bridge ([6f5e70b5](https://github.com/espressif/esp-iot-bridge/commit/6f5e70b5349d5808b46d1ae8502c49391056c945))
- Remove the support for idf4.x ([3388bde9](https://github.com/espressif/esp-iot-bridge/commit/3388bde999c880f558e3911c5b9d4d82724bc6bf))
- Post dhcps_change_cb when esp_bridge_netif_set_ip_info ([ecf7df94](https://github.com/espressif/esp-iot-bridge/commit/ecf7df9418d640b9d4eef5a9c25f6cc320a918f0))

### Doc

- docs: update readme ([fa19a2f8](https://github.com/espressif/esp-iot-bridge/commit/fa19a2f89b4b4bedefbfa6921238f583df877065))

## v0.11.4 - 2024.4.26

### Bugfix

- Fix the IP allocation conflict caused by updating data forwarding netif DNS information.

## v0.11.3 - 2024.4.7

### Chore

- include lwip/lwip_napt.h

## v0.11.2 - 2024.3.29

### Enhancements

- Support setting IP info for netifs

## v0.11.1 - 2024.2.18

### Chore

- Change some log output level
- fix undefined IP_NAPT_PORTMAP

## v0.11.0 - 2023.12.8

### Enhancements

- Update the DNS information of the external netif to the data forwarding netif.

## v0.10.0 - 2023.11.13

### Enhancements

- Support ESP32C6 SDIO netif
- Add esp_bridge_wifi_set_config API
- Remove modom function on idf4.3

## v0.9.0 - 2023.9.21

### Enhancements

- Support SPI and SDIO drivers as external netif

## v0.8.0 - 2023.9.15

### Enhancements

- Update SPI and SDIO drivers

## v0.7.2 - 2023.8.10

### Enhancements

- Update iot_bridge component yml, the idf component manager now supports uploading components with rules.

## v0.7.1 - 2023.8.1

### Enhancements

- Add limit to the length of the SoftAP SSID and password strings

### Docs

- Update images url

## v0.7.0 - 2023.6.20

### Enhancements

- Add 4g nic, wired nic, wireless nic examples

## v0.6.0 - 2023.6.19

### Supported ESP-IDF Version

- Add v5.1

### Supported Socs

- ESP32-C6
- ESP32-H2

### Enhancements

- feature: Make sure SOFTAP_MAX_CONNECT_NUMBER is not larger than DHCPS_MAX_STATION_NUM

### Docs

- Update images and hyperlinks

## v0.5.0 - 2023.4.3

### Supported Socs

- ESP32-C2

## v0.4.0 - 2023.3.16

### Supported ESP-IDF Version

- Add v4.3

## v0.3.0 - 2023.3.9

### Enhancements

- Add multiple bridging interfaces(Ethernet, USB, SPI, SDIO)

## v0.2.0 - 2023.2.24

### Enhancements

- Provide 4G network card function for other devices to access the internet
- Provide 4G Hotspot function that can provide accessing the internet for other devices

## v0.1.0 - 2022.12.26

This is the first released version for iot-bridge component, more detailed descriptions about the project, please refer to [User_Guide](https://github.com/espressif/esp-iot-bridge/blob/master/components/iot_bridge/User_Guide.md).

### Enhancements

- Provide Wi-Fi router function that can provide accessing the internet for other devices
- Provide Wi-Fi network card function for other devices to access the internet
- Provide wired ethernet network card function for other devices to access the internet

### Supported Socs

- ESP32
- ESP32-C3
- ESP32-S2
- ESP32-S3

### Supported ESP-IDF Version

- v4.4
- v5.0
