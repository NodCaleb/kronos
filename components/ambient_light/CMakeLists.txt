# Ambient light component: photo-resistor ADC input driving the panel brightness.
#
# Sources are compiled only when CONFIG_KRONOS_AUTO_BRIGHTNESS is set (LED matrix backend).
# REQUIRES must not depend on CONFIG_* options (ESP-IDF reads requirements before the
# configuration is loaded), so only the source list is conditional.

if(CONFIG_KRONOS_AUTO_BRIGHTNESS)
    set(AMBIENT_LIGHT_SRCS "ambient_light.c" "light_sensor.c" "brightness_ctrl.c")
else()
    set(AMBIENT_LIGHT_SRCS "")
endif()

idf_component_register(
    SRCS ${AMBIENT_LIGHT_SRCS}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    PRIV_REQUIRES freertos esp_adc log
)
