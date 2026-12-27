idf_component_register(
    SRCS "main.cpp" "eth_link.cpp"
    INCLUDE_DIRS "." "../include"
    PRIV_REQUIRES nightmarenetwork esp_wifi esp_driver_gpio esp_eth esp_netif esp_event nvs_flash esp_timer lwip)
