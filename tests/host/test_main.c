#include "unity.h"
#include <stdio.h>

void setUp(void)    {}
void tearDown(void) {}

void run_weather_parser_tests(void);
void run_time_format_tests(void);
void run_app_config_tests(void);
void run_status_builder_tests(void);
void run_matrix_render_tests(void);
void run_display_format_tests(void);
void run_payload_builder_tests(void);
void run_display_matrix_tests(void);
void run_brightness_ctrl_tests(void);

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);   /* keep output ordered if a test aborts */
    UNITY_BEGIN();
    run_weather_parser_tests();
    run_time_format_tests();
    run_app_config_tests();
    run_status_builder_tests();
    run_matrix_render_tests();
    run_display_format_tests();
    run_payload_builder_tests();
    run_display_matrix_tests();
    run_brightness_ctrl_tests();
    return UNITY_END();
}
