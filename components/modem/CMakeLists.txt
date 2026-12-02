idf_component_register(SRCS "source/modem.c" "source/modem_http_parse.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_driver_uart esp_driver_gpio)