cmake_minimum_required(VERSION 3.20)
project(selene LANGUAGES C)


set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SELENE_USE_LLVM "Link LLVM-C backend" OFF)
option(SELENE_ASAN     "Enable ASan + UBSan in Debug builds" ON)

set(SELENE_WARNINGS
    -Wall -Wextra -Wpedantic
    -Wshadow -Wconversion -Wdouble-promotion
    -Wstrict-prototypes
    -Wundef -Wformat=2 -fno-common
) # -Wmissing-prototypes

file(GLOB LIB_SRCS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.c")
add_library(selene STATIC ${LIB_SRCS})

target_include_directories(selene PUBLIC  "${CMAKE_SOURCE_DIR}/src")
target_include_directories(selene SYSTEM PUBLIC "${CMAKE_SOURCE_DIR}/thirdparty/")
target_compile_options(selene PRIVATE ${SELENE_WARNINGS})

if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND SELENE_ASAN)
    target_compile_options(selene PUBLIC -g3 -O0 -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(selene    PUBLIC -fsanitize=address,undefined)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT lto_ok)
    if(lto_ok)
        set_property(TARGET selene PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()
endif()

if(SELENE_USE_LLVM)
    find_package(LLVM REQUIRED CONFIG)
    target_include_directories(selene SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(selene PUBLIC ${LLVM_DEFINITIONS})
    llvm_map_components_to_libnames(LLVM_LIBS core target x86)
    target_link_libraries(selene PUBLIC ${LLVM_LIBS})
endif()

add_executable(selenec "${CMAKE_SOURCE_DIR}/main.c")
target_compile_options(selenec PRIVATE ${SELENE_WARNINGS})
target_link_libraries(selenec PRIVATE selene)

enable_testing()
file(GLOB TEST_SRCS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/test_*.c")
foreach(test_src ${TEST_SRCS})
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_compile_options(${test_name} PRIVATE ${SELENE_WARNINGS})
    target_link_libraries(${test_name} PRIVATE selene)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
