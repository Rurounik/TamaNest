cmake_minimum_required(VERSION 3.22)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../../components/t18_core" "${CMAKE_CURRENT_LIST_DIR}/../../../components/tama_core")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(tn_on_fixture)

# This define is restricted to the offline QEMU runner.
idf_component_get_property(t18_lib t18_core COMPONENT_LIB)
target_compile_definitions(${t18_lib} PRIVATE TN_QEMU_SPLIT_SRAM=1)
