set(app_src wifi_sta.c)
set(pri_req esp_wifi esp_event esp_netif lwip)
idf_component_register(SRCS ${app_src}
                    INCLUDE_DIRS "."
                    REQUIRES ${pri_req})