idf_component_register(SRCS main.c core.c board.c net.c store.c ui.c INCLUDE_DIRS .
  PRIV_REQUIRES esp_wifi esp_http_client esp_netif nvs_flash esp_partition esp_timer esp_lcd mbedtls
                esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_ledc esp_driver_spi)
