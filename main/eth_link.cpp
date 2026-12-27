#include "eth_link.h"

#include <driver/gpio.h>

#include <atomic>
#include <esp_check.h>
#include <esp_eth.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>

// ESP32-S31-Function-CoreBoard-1. MDC 5, MDIO 6 and the RGMII pins (8-19) are
// ESP-IDF's defaults for this chip; the PHY reset is the board's.
// Source: ESP-IDF v6.1.1, examples/ethernet/basic.
static constexpr int PhyResetGpio = 7;

static const char *TAG = "eth";
static std::atomic<bool> s_hasAddress{false};

// Extended registers of the YT8531: address through 0x1E, data through 0x1F.
static esp_err_t updateExtRegister(esp_eth_handle_t eth, uint32_t ext, uint32_t clear, uint32_t set)
{
    uint32_t value = ext;
    esp_eth_phy_reg_rw_data_t reg = {};
    reg.reg_value_p = &value;
    reg.reg_addr = 0x1E;
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth, ETH_CMD_WRITE_PHY_REG, &reg), TAG, "select 0x%lx", (unsigned long)ext);
    reg.reg_addr = 0x1F;
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth, ETH_CMD_READ_PHY_REG, &reg), TAG, "read 0x%lx", (unsigned long)ext);
    value = (value & ~clear) | set;
    return esp_eth_ioctl(eth, ETH_CMD_WRITE_PHY_REG, &reg);
}

// The generic PHY driver is not enough for this PHY on RGMII: a reset leaves
// auto-negotiation off, and both clocks need about 2 ns of delay.
static esp_err_t setUpYt8531(esp_eth_handle_t eth)
{
    bool autoNegotiate = true;
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(eth, ETH_CMD_S_AUTONEGO, &autoNegotiate), TAG, "auto-negotiation");
    ESP_RETURN_ON_ERROR(updateExtRegister(eth, 0xA001, 0, 1U << 8), TAG, "RX delay");
    return updateExtRegister(eth, 0xA003, 0xFF, (13U << 4) | 13U);
}

static void onEvent(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT && id == IP_EVENT_ETH_GOT_IP)
    {
        const auto *event = static_cast<ip_event_got_ip_t *>(data);
        ESP_LOGW(TAG, "address " IPSTR, IP2STR(&event->ip_info.ip));
        s_hasAddress = true;
    }
    else if ((base == IP_EVENT && id == IP_EVENT_ETH_LOST_IP) ||
             (base == ETH_EVENT && (id == ETHERNET_EVENT_DISCONNECTED || id == ETHERNET_EVENT_STOP)))
    {
        if (s_hasAddress.exchange(false))
            ESP_LOGW(TAG, "link down");
    }
}

static esp_err_t begin()
{
    eth_mac_config_t macConfig = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phyConfig = ETH_PHY_DEFAULT_CONFIG();
    phyConfig.phy_addr = -1; // find it on the bus
    phyConfig.reset_gpio_num = static_cast<gpio_num_t>(PhyResetGpio);
    eth_esp32_emac_config_t emacConfig = ETH_ESP32_EMAC_DEFAULT_CONFIG();

    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emacConfig, &macConfig);
    esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phyConfig);
    ESP_RETURN_ON_FALSE(mac != nullptr && phy != nullptr, ESP_FAIL, TAG, "no MAC or PHY");

    esp_eth_handle_t eth = nullptr;
    esp_eth_config_t config = ETH_DEFAULT_CONFIG(mac, phy);
    ESP_RETURN_ON_ERROR(esp_eth_driver_install(&config, &eth), TAG, "driver install");
    ESP_RETURN_ON_ERROR(setUpYt8531(eth), TAG, "YT8531 set-up");

    esp_netif_config_t netifConfig = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *netif = esp_netif_new(&netifConfig);
    ESP_RETURN_ON_ERROR(esp_netif_attach(netif, esp_eth_new_netif_glue(eth)), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr), TAG, "events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, onEvent, nullptr), TAG, "events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_LOST_IP, onEvent, nullptr), TAG, "events");
    return esp_eth_start(eth);
}

bool ethLinkBegin()
{
    // Either may already exist: the library creates them for the radio too.
    esp_netif_init();
    const esp_err_t loop = esp_event_loop_create_default();
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE)
        return false;
    if (begin() != ESP_OK)
        return false;
    // The TLS uplink waits for a valid clock, and the library's own time sync
    // only runs over Wi-Fi.
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    return esp_netif_sntp_init(&sntp) == ESP_OK;
}

bool ethLinkReady()
{
    return s_hasAddress;
}
