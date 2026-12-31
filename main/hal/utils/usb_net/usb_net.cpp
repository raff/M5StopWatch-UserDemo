/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "usb_net.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <esp_err.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_private/usb_phy.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/ip_addr.h>
#include <tinyusb.h>
#include <tinyusb_default_config.h>
#include <tinyusb_net.h>
#include <tusb.h>

namespace usb_net {
namespace {

constexpr const char* _tag                  = "USB-Net";
constexpr int _tx_attempts                  = 5;
constexpr TickType_t _tx_retry_delay        = pdMS_TO_TICKS(2);
constexpr TickType_t _tx_timeout            = pdMS_TO_TICKS(100);
constexpr TickType_t _disconnect_time       = pdMS_TO_TICKS(50);
constexpr uint8_t _mac_locally_administered = 0x02;

esp_netif_t* _netif    = nullptr;
bool _driver_installed = false;
bool _net_initialized  = false;

// Runs in the TinyUSB task. The buffer is only valid during the call, so lwIP gets a copy.
esp_err_t on_usb_receive(void* buffer, uint16_t len, void*)
{
    void* copy = malloc(len);
    if (copy == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    memcpy(copy, buffer, len);
    return esp_netif_receive(_netif, copy, len, nullptr);
}

void free_rx_buffer(void*, void* buffer)
{
    free(buffer);
}

// Runs in the lwIP task. Briefly wait for a free USB buffer rather than leaving every full queue to TCP retransmission.
esp_err_t transmit(void*, void* buffer, size_t len)
{
    esp_err_t ret = ESP_FAIL;
    for (int attempt = 0; attempt < _tx_attempts; ++attempt) {
        ret = tinyusb_net_send_sync(buffer, len, nullptr, _tx_timeout);
        if (ret != ESP_FAIL) {
            break;
        }
        vTaskDelay(_tx_retry_delay);
    }
    return ret;
}

bool create_netif(const uint8_t (&mac)[6])
{
    // No gateway: the DHCP server then omits the router option, so the host keeps its own default route.
    esp_netif_ip_info_t ip_info = {};
    IP4_ADDR(&ip_info.ip, 192, 168, 7, 1);
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0);

    esp_netif_inherent_config_t base = {};
    base.flags                       = static_cast<esp_netif_flags_t>(ESP_NETIF_DHCP_SERVER | ESP_NETIF_FLAG_AUTOUP);
    base.ip_info                     = &ip_info;
    base.if_key                      = "USB_NCM";
    base.if_desc                     = "usb";
    base.route_prio                  = 1;
    memcpy(base.mac, mac, sizeof(base.mac));

    static int driver_handle           = 0;  // esp_netif requires a non-null handle, the driver itself is a singleton
    esp_netif_driver_ifconfig_t driver = {};
    driver.handle                      = &driver_handle;
    driver.transmit                    = transmit;
    driver.driver_free_rx_buffer       = free_rx_buffer;

    esp_netif_config_t config = {};
    config.base               = &base;
    config.driver             = &driver;
    config.stack              = ESP_NETIF_NETSTACK_DEFAULT_ETH;

    _netif = esp_netif_new(&config);
    if (_netif == nullptr) {
        return false;
    }
    esp_netif_action_start(_netif, nullptr, 0, nullptr);
    return esp_netif_is_netif_up(_netif);
}

// usb_del_phy() leaves the PHY routed to USB OTG. Without this the serial port, and flashing, stay dead until a reset.
void restore_usb_serial_jtag()
{
    usb_phy_config_t config = {};
    config.controller       = USB_PHY_CTRL_SERIAL_JTAG;
    config.target           = USB_PHY_TARGET_INT;
    config.otg_mode         = USB_PHY_MODE_DEFAULT;
    config.otg_speed        = USB_PHY_SPEED_UNDEFINED;

    usb_phy_handle_t phy = nullptr;
    const esp_err_t ret  = usb_new_phy(&config, &phy);
    if (ret != ESP_OK) {
        ESP_LOGE(_tag, "restore USB Serial/JTAG failed: %s", esp_err_to_name(ret));
        return;
    }
    usb_del_phy(phy);
}

}  // namespace

bool start()
{
    // The device and host ends of the link need different addresses.
    uint8_t device_mac[6] = {};
    esp_err_t ret         = esp_read_mac(device_mac, ESP_MAC_ETH);
    if (ret != ESP_OK) {
        ESP_LOGE(_tag, "read mac failed: %s", esp_err_to_name(ret));
        return false;
    }

    if (!create_netif(device_mac)) {
        ESP_LOGE(_tag, "create netif failed");
        stop();
        return false;
    }

    const tinyusb_config_t usb_config = TINYUSB_DEFAULT_CONFIG();
    ret                               = tinyusb_driver_install(&usb_config);
    if (ret != ESP_OK) {
        ESP_LOGE(_tag, "tinyusb install failed: %s", esp_err_to_name(ret));
        stop();
        restore_usb_serial_jtag();
        return false;
    }
    _driver_installed = true;

    // Installing the driver clears the string descriptors, so the host MAC string must be set afterwards.
    tinyusb_net_config_t net_config = {};
    memcpy(net_config.mac_addr, device_mac, sizeof(net_config.mac_addr));
    net_config.mac_addr[0] ^= _mac_locally_administered;
    net_config.on_recv_callback = on_usb_receive;
    ret                         = tinyusb_net_init(&net_config);
    if (ret != ESP_OK) {
        ESP_LOGE(_tag, "tinyusb net init failed: %s", esp_err_to_name(ret));
        stop();
        return false;
    }
    _net_initialized = true;

    ESP_LOGI(_tag, "started, %s", Url);
    return true;
}

void stop()
{
    // Drop off the bus first so no frame is in flight in the TinyUSB task while things are torn down, and so the host
    // sees a real disconnect before USB Serial/JTAG shows up.
    if (_driver_installed) {
        tud_disconnect();
        vTaskDelay(_disconnect_time);
    }

    // Runs through the lwIP task, so no transmit is pending once it returns.
    if (_netif != nullptr) {
        esp_netif_action_stop(_netif, nullptr, 0, nullptr);
    }

    if (_driver_installed) {
        const esp_err_t ret = tinyusb_driver_uninstall();
        if (ret != ESP_OK) {
            ESP_LOGE(_tag, "tinyusb uninstall failed: %s", esp_err_to_name(ret));
        }
        _driver_installed = false;
        restore_usb_serial_jtag();
    }

    if (_net_initialized) {
        tinyusb_net_deinit();
        _net_initialized = false;
    }

    if (_netif != nullptr) {
        esp_netif_destroy(_netif);
        _netif = nullptr;
    }
}

}  // namespace usb_net
