set(app_src dht11.c)
set(pri_req driver esp_timer input_iot output_iot)
idf_component_register(SRCS ${app_src}
                    INCLUDE_DIRS "."
                    REQUIRES ${pri_req})
