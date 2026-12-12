cmake_minimum_required(VERSION 3.16)
project(smart_light_policy_tests C)
enable_testing()
add_executable(test_model test_model.c ../main/app_model.c ../main/app_remote.c ../main/app_cloud_policy.c
    ../main/app_feature_policy.c
    ../main/app_button_policy.c)
target_include_directories(test_model PRIVATE ../main/include)
set_property(TARGET test_model PROPERTY C_STANDARD 11)
if(MSVC)
    target_compile_options(test_model PRIVATE /W4 /WX)
else()
    target_compile_options(test_model PRIVATE -Wall -Wextra -Werror)
endif()
add_test(NAME light_policy COMMAND test_model)
