/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

/**
 * Ethernet over USB (CDC-NCM) on the USB-C port.
 *
 * The ESP32-S3 has one internal USB PHY, shared by USB Serial/JTAG and USB OTG. While the network is up the serial port
 * is gone from the host, so it is only started on demand and stop() gives the PHY back to USB Serial/JTAG.
 */
namespace usb_net {

constexpr const char* Url = "http://192.168.7.1";

/** Requires esp_netif_init() and the default event loop. Cleans up after itself on failure. */
bool start();
void stop();

}  // namespace usb_net
