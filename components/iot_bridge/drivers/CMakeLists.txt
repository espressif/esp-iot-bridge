if (CONFIG_BRIDGE_DRIVER_LEGACY)
    set(sub_srcs
        "drivers/legacy/src/network_adapter.c"
        "drivers/legacy/src/mempool.c"
        "drivers/legacy/src/mempool_ll.c"
    )
    set(drivers_include
        "drivers/include"
        "drivers/legacy/include"
    )
    if (CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
        list(APPEND sub_srcs "drivers/legacy/src/sdio_slave_api.c")
    endif()
    if (CONFIG_BRIDGE_EXTERNAL_NETIF_SPI OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
        list(APPEND sub_srcs "drivers/legacy/src/spi_slave_api.c")
    endif()
    if (CONFIG_BRIDGE_BT_ENABLED)
        list(APPEND sub_srcs "drivers/legacy/src/slave_bt.c")
    endif()
else()
    set(sub_srcs
        "drivers/common/eh_common/src/eh_check.c"
        "drivers/common/eh_frame/src/eh_frame.c"
        "drivers/common/eh_mempool/src/eh_mempool.c"
        "drivers/common/eh_mempool/src/eh_mempool_ll.c"
    )

    set(drivers_include
        "drivers/include"
        "drivers/common/eh_common/include"
        "drivers/common/eh_frame/include"
        "drivers/common/eh_mempool/include"
        "drivers/common/eh_tlv/include"
    )

    if (CONFIG_BRIDGE_DRIVER_ROLE_HOST)
        list(APPEND sub_srcs
            "drivers/host/src/network_adapter_host.c"
            "drivers/host/src/eh_host_mcu_transport_init.c"
            "drivers/host/src/eh_host_mcu_transport_channels.c"
            "drivers/host/src/eh_host_mcu_transport_state.c"
            "drivers/host/src/eh_host_mcu_transport_init_event.c"
            "drivers/host/src/eh_host_mcu_transport_send_caps.c"
            "drivers/host/src/eh_host_pkt_stats.c"
            "drivers/host/src/eh_host_mcu_hci.c"
            "drivers/host/port/src/eh_host_port_dma.c"
            "drivers/host/port/src/eh_host_port_sync.c"
            "drivers/host/port/src/eh_host_port_queue.c"
            "drivers/host/port/src/eh_host_port_stream_buffer.c"
            "drivers/host/port/src/eh_host_port_task.c"
            "drivers/host/port/src/eh_host_port_gpio.c"
            "drivers/host/port/src/eh_host_port_power.c"
            "drivers/host/port/src/eh_host_port_transport_defaults.c"
            "drivers/host/port/src/eh_host_port_transport_config.c"
        )
        if (CONFIG_BRIDGE_EXTERNAL_NETIF_SPI OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
            list(APPEND sub_srcs "drivers/host/src/eh_host_bus_spi.c")
        endif()
        if (CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
            list(APPEND sub_srcs
                "drivers/host/src/eh_host_bus_sdio.c"
                "drivers/host/port/src/eh_host_port_sdio.c"
            )
        endif()
        list(APPEND drivers_include
            "drivers/host/include"
            "drivers/host/src"
            "drivers/host/port/include"
        )
    else()
        list(APPEND sub_srcs
            "drivers/slave/src/network_adapter.c"
            "drivers/slave/src/eh_cp_transport_gpio_pin_guard.c"
        )
        if (CONFIG_BRIDGE_EXTERNAL_NETIF_SDIO OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SDIO)
            list(APPEND sub_srcs "drivers/slave/src/eh_cp_transport_sdio.c")
        endif()
        if (CONFIG_BRIDGE_EXTERNAL_NETIF_SPI OR CONFIG_BRIDGE_DATA_FORWARDING_NETIF_SPI)
            list(APPEND sub_srcs "drivers/slave/src/eh_cp_transport_spi.c")
        endif()
        if (CONFIG_BRIDGE_BT_ENABLED)
            list(APPEND sub_srcs "drivers/slave/src/slave_bt.c")
        endif()
        list(APPEND drivers_include
            "drivers/slave/include"
            "drivers/slave/include/common"
            "drivers/slave/private_include"
        )
    endif()
endif()

set(include_dirs "${include_dirs}" "${drivers_include}" PARENT_SCOPE)
set(srcs "${srcs}" "${sub_srcs}" PARENT_SCOPE)
