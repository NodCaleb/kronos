# Display component: exactly one backend is compiled, chosen by Kconfig
# (components/display/Kconfig.projbuild).
#
# REQUIRES must not depend on CONFIG_* options (ESP-IDF reads requirements before the
# configuration is loaded), so the backend component is linked after registration.

if(CONFIG_KRONOS_DISPLAY_OLED)
    set(DISPLAY_SRCS "display_oled.c")
elseif(CONFIG_KRONOS_DISPLAY_LED_MATRIX)
    file(GLOB MATRIX_SRCS RELATIVE ${COMPONENT_DIR} CONFIGURE_DEPENDS
         matrix/*.c matrix/*.cpp matrix/assets/*.c)
    set(DISPLAY_SRCS ${MATRIX_SRCS})
    if(EXISTS ${COMPONENT_DIR}/display_format.c)
        list(APPEND DISPLAY_SRCS "display_format.c")
    endif()
else()
    set(DISPLAY_SRCS "")
endif()

idf_component_register(
    SRCS ${DISPLAY_SRCS}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "matrix" "matrix/assets"
    PRIV_REQUIRES esp_timer
)

if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    if(CONFIG_KRONOS_DISPLAY_OLED)
        idf_component_optional_requires(PRIVATE nopnop2002__ssd1306)
    elseif(CONFIG_KRONOS_DISPLAY_LED_MATRIX)
        idf_component_optional_requires(PRIVATE esphome__esp-hub75)
    else()
        message(FATAL_ERROR "display: select a backend (CONFIG_KRONOS_DISPLAY_LED_MATRIX or CONFIG_KRONOS_DISPLAY_OLED)")
    endif()
endif()
