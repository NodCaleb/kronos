idf_component_register(
    SRCS "main.c" "status_builder.c" "payload_builder.c"
    INCLUDE_DIRS "."
    REQUIRES
        time_sync
        display
        app_config
        app_state
        error_handler
        wifi_manager
        weather_service
        ambient_light
)
