<!--
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
-->

# AhoyDTU 0.9 – Changelog

What began in October 2024 as a planned design update has evolved into a comprehensive overhaul of AhoyDTU. In addition to the new user interface, radio communication, data processing and numerous interfaces have been rebuilt. Intelligent power control, power metering and solar yield forecasting further extend the feature set.

> **Important when migrating from Ahoy 0.8:** A direct update to 0.9 is not possible because the partition layout and settings structure have changed. Back up your data, install the matching factory firmware via USB, erase the entire flash for a clean installation and configure Ahoy again. Do not re-import old settings.
>
> **Display compatibility:** Ahoy 0.9.0 does not support ePaper displays. The display settings in this release list OLED models only.

## User interface and setup

- Completely redesigned, responsive web interface with light and dark modes, collapsible navigation and consistent settings dialogs.
- Redesigned dashboard and live view with inverter status, aggregate values, DC inputs, power data, alarms and radio statistics.
- Live updates via WebSockets with improved reconnection following interruptions or restarts.
- Reworked setup wizard with Wi-Fi scanning, connection checks, an optional administrator password and online updates.
- Multilingual firmware: German, English, French and Dutch in a single image. Extended, localized help directly within the settings.
- Improved login, password recovery within a limited time window, and better protection of control commands and updates.

## Inverters and radio communication

- Fundamentally reworked communication with dedicated radio and processing components, optimized command queuing and a new NRF24 driver.
- Revised CMT2300A communication, including automatic channel hopping depending on the detected radio firmware, optimized frequency search, and improved receive and transmit management.
- Support for additional inverters, including HMS-1000-2T and MIT-5000-8T, along with adaptations for newer HMS firmware and additional serial number variants.
- Support for the encrypted radio protocol used by certain HM inverters.
- Improved processing of multi-frame radio packets, power limits, persistent limits, inverter acknowledgements and on/off commands.
- More informative radio diagnostics with inverter and DTU RSSI, TX/RX loss rates and resettable radio statistics.
- Reworked inverter states, standby indication, alarm processing and nighttime communication management. Improved presentation of three-phase inverters.

## Zero export (ZeroExport)

- Completely reworked power control based on the central data processing system.
- Multiple independently configurable control groups, each containing one power meter and one or more inverters.
- Control based on aggregate grid power or a selected phase, with a configurable target value.
- Individual minimum and maximum power settings and priorities per inverter, plus adjustable controller parameters per group. Improved processing of updated measurements and power-limit acknowledgements.
- Dedicated live overview displaying control status, measured values, power limits and group information.
- MQTT control of selected ZeroExport parameters, for example from Home Assistant or ioBroker.

**Note:** Achievable control accuracy depends on factors including measurement intervals, network and radio connectivity, the inverter and load changes. A low persistent startup limit is recommended, but does not guarantee fail-safe operation.

## Power meters (Powermeter)

- New, flexible power meter system supporting multiple meters and a dedicated live view.
- Support for external power meters via HTTP and MQTT, including Shelly 3EM and Pro 3EM, Tasmota, Ottelo SML (Tasmota Scripter and TinyC VM), Tibber Pulse, SHRDZM and everHome EcoTracker. Available measurements depend on the selected type and device.
- Support for the Shelly Pro 3EM Ahoyscript providing net power and balanced import/export energy readings.
- Acquisition of grid power, individual phase power and import/export energy counters where supplied by the meter.
- Reworked measurement acquisition with state management, asynchronous HTTP polling, MQTT reception, freshness monitoring and the ability to publish Ahoy measurements via MQTT.

## History and solar yield forecast

- Redesigned history with power and yield charts for the past 24 hours, interactive time markers and comparable presentation of solar yield, measured values and forecasts.
- New solar yield forecasting using forecast.solar, supporting multiple array orientations with configurable DC power, azimuth, tilt and update intervals.
- Improved calculation and display of total power, daily and cumulative yield, peak values and their timestamps.
- History data is saved in the ESP's internal RTC memory every five minutes. The latest stored data survives a normal reboot, but not a power cycle; it can also be lost in a crash.

## MQTT, Home Assistant and REST API

- Extensively reworked asynchronous MQTT service with improved reconnection, queues, delivery, QoS and retain handling.
- New and revised MQTT topics for inverters, aggregate values, DTU diagnostics and control commands. Review existing external MQTT integrations when migrating.
- Extended MQTT Discovery for Home Assistant with additional sensors and diagnostics, improved device and entity mapping, and controls for supported functions.
- Reworked REST API for retrieving data and controlling inverters, with more robust handling of invalid input and improved preparation of measurement data.

## Hardware, display and networking

- Revised firmware variants for ESP32-WROOM-32, ESP32-S3 with different flash capacities and OpenDTU Fusion. PSRAM use depends on the selected build.
- Dedicated variants for Fusion 2.2: 2.2a without PSRAM for NRF24 and CMT, and 2.2b with 8 MB octal PSRAM for CMT. On an unmodified Fusion 2.2 board with octal PSRAM enabled, NRF24 must not be enabled because of conflicting GPIO assignments.
- Revised display support with separate display processing, a shared I²C bus, enhanced visuals, signal strength indication, time-based display control and PIR support.
- Support for an optional DS3231 real-time clock and external I²C EEPROM for future extensions. The EEPROM is not an automatic settings backup.
- Improved Wi-Fi and Ethernet management, including connection setup, reconnection, static network configuration and W5500 support.
- New WireGuard VPN integration and expanded syslog support. Configurable time zones and revised time scheduling.

## Installation, updates and diagnostics

- New partition layout and revised settings storage, including more robust write operations and import/export within the new version.
- Online updates for Ahoy 0.9 in addition to local firmware uploads, with version detection, progress indication and a redesigned update dialog.
- On supported hardware and when enabled: inverter firmware updates and grid profile management. Use only matching firmware; grid profiles should be changed only by appropriately qualified electrical professionals.
- Revised system information with memory, network, radio, MQTT and runtime diagnostics, information about the external RTC and additional system actions.
- Significantly extended web console with colored messages, log levels, module and text filters including regular expressions, pause, copy and download functions, and improved handling of extensive logs.

## Technical foundations and quality assurance

- New central data management (DataManager) and aggregation logic as a shared foundation for live views, history, display, MQTT and ZeroExport.
- Extensively revised component management, timers, background processing and synchronization to improve resource usage and responsiveness.
- Improved memory management, including PSRAM use, smaller or on-demand buffers, reduced heap fragmentation and revised JSON processing.
- Updates to core libraries, improved build and factory image generation, CCache support and automated build checks.
- Expanded automated unit tests for areas including radio communication, data management, inverters, MQTT, HTTP, power meters, ZeroExport and timers; consistent code formatting and CI checks.

## Accompanying the release

- Modernized Ahoy website with a web flasher for online installation and local factory images, automatic firmware checks, binary version detection, hardware checks and a serial console.
- Bilingual user documentation with setup assistance, hardware and wiring examples, search and an interactive live demo for exploring Ahoy.

---

Special thanks to all testers and community members whose commitment, patience and personal time have contributed to this release.
