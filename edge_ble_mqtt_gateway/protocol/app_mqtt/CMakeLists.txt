set(app_src app_mqtt.c)
set(pri_req mqtt esp_event esp_netif lwip)
idf_component_register(SRCS ${app_src}
                    INCLUDE_DIRS "."
                    REQUIRES ${pri_req}
                    EMBED_TXTFILES "certs/client.crt"
                                   "certs/client.key"
                                   "certs/mosquitto.org.crt")
