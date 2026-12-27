// NightMare gateway v2: ESP32-S31-Function-CoreBoard-1, wired uplink.
//
//   ESP-NOW children ─┐
//   TCP nodes ────────┼─> gateway core ──> MQTT over Ethernet
//
// The Wi-Fi radio is on for ESP-NOW only. It never joins an access point.
#include <Gateway/NightMareGateway.h>
#include <Network/WiFiRadio/NmWifiRadio.h>
#include <esp_log.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <string>

#include "creds.h"
#include "eth_link.h"

// On every tick, because the library may restart the radio, which resets it.
static void holdChannel()
{
    if (WiFiRadio_running() && WiFiRadio_channel() != CONFIG_GW_ESPNOW_CHANNEL)
        esp_wifi_set_channel(CONFIG_GW_ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
}

static NightMareGatewayConfig gatewayConfig()
{
    static const uint8_t psk[] = NM_ESPNOW_PSK;
    NightMareGatewayConfig config;
    config.espnowConfig.psk = psk;
    config.espnowConfig.pskLength = sizeof(psk) - 1; // not the terminator
#if NM_GATEWAY_TCP
    config.tcpConfig.key = psk;
    config.tcpConfig.keyLength = sizeof(psk) - 1;
#endif
    config.ipReady = ethLinkReady; // radioReady stays the library's
    config.onTick = holdChannel;

    NightMareMqttConfig &mqtt = config.mqttConfig;
    mqtt.uplink = NightMareGatewayUplink::REMOTE;
    mqtt.host = REMOTE_MQTT_URL;
    mqtt.port = REMOTE_MQTT_PORT;
    mqtt.tls = true;
    mqtt.caCertificate = ROOT_CA;
    mqtt.username = MQTT_USER;
    mqtt.password = MQTT_PASSWD;
    return config;
}

extern "C" void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_WARN);
    esp_err_t nvs = nvs_flash_init();
    if (nvs == ESP_ERR_NVS_NO_FREE_PAGES || nvs == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs);

    if (!ethLinkBegin())
        ESP_LOGE("main", "Ethernet did not start; ESP-NOW children still work");
    if (!NightMareGateway_init(gatewayConfig()))
        ESP_LOGE("main", "Gateway did not start: check its configuration");
    while (true)
    {
        NightMareGateway_tick(); // returns at once with NM_GATEWAY_OWN_TASK
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
