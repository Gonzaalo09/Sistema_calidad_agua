idf_component_register(SRCS "source/ota.c" "source/ota_decision.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES modem app_update esp_app_format)
