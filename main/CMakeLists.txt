idf_component_register(SRCS "prj.c"
                            "led/led_task.c"
                            "wifi/wifi_task.c"
                            "http/http_task.c"
                    INCLUDE_DIRS "."
                                 "led"
                                 "wifi"
                                 "http"
                                 )
