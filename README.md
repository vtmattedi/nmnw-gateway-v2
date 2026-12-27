# NightMare Gateway v2

A NightMare gateway for the ESP32-S31-Function-CoreBoard-1, with the board's own Ethernet as the uplink. It is a project of its own, separate from Holmes (ESP32-S3); both use the gateway in the NightMareNetwork library. The Wi-Fi radio carries ESP-NOW only and joins no network.

**State:** compiles for the S31 with ESP-IDF v6.1.1. Never run on hardware. It has no web dashboard, status LED or temperature sensor yet. Plan: [improvements/08-s31-and-zigbee.md](../../improvements/08-s31-and-zigbee.md).

## Set up

Needs ESP-IDF **v6.1.1**, the first release that lists the S31 as supported. PlatformIO is not used here.

```sh
git submodule update --init                    # NightMareNetwork
cp include/creds.example.h include/creds.h    # fill in
idf.py set-target esp32s31
idf.py build
```

## Board

| What | Where |
| --- | --- |
| Ethernet PHY | YT8531, RGMII on GPIO 8-19 |
| MDC, MDIO, PHY reset | GPIO 5, 6, 7 |
| Console | UART0, on the USB-C port marked UART |
| RGB LED | GPIO 60 |
| Boot button | GPIO 61 |

GPIO 5-19 belong to Ethernet: do not use them for anything else.

The radio is only for ESP-NOW, so the gateway picks its channel (`GW_ESPNOW_CHANNEL` in menuconfig, default 9) and stays on it. Children search every channel and find it.

## License

Licensed under the GNU Affero General Public License, Version 3. See [LICENSE](LICENSE) and [NOTICE](NOTICE). Third-party dependencies retain their respective licenses.
