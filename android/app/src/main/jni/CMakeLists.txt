cmake_minimum_required(VERSION 3.22.1)
project("client_jni")

# Path to the shared C library sources
set(LIB_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../src")

add_library(client_jni SHARED
    client_jni.c
    ${LIB_SRC_DIR}/net_utils.c
    ${LIB_SRC_DIR}/file_transfer.c
    ${LIB_SRC_DIR}/client_lib.c
)

target_include_directories(client_jni PRIVATE
    ${LIB_SRC_DIR}
)

target_link_libraries(client_jni
    android
    log
)
