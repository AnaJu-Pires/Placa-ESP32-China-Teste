# só tem o .h com os pinos
idf_component_register(INCLUDE_DIRS "include"
                       REQUIRES esp_driver_gpio)
