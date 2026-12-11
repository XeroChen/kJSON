cmake_minimum_required(VERSION 3.10)
project(kjson VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Options
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
option(ENABLE_FUZZING "Enable fuzzing build" OFF)
option(ENABLE_BENCHMARKS "Build the SAX benchmark against YAJL 2" OFF)

if(ENABLE_FUZZING)
    add_executable(kjson_fuzz test/fuzz_harness.c)
    target_link_libraries(kjson_fuzz kjson)

    find_program(AFL_FUZZ_EXECUTABLE afl-fuzz)
    if(AFL_FUZZ_EXECUTABLE)
        add_custom_target(fuzz
            COMMAND ${AFL_FUZZ_EXECUTABLE} -i ${CMAKE_SOURCE_DIR}/test/corpus -o ${CMAKE_BINARY_DIR}/fuzz_out -- $<TARGET_FILE:kjson_fuzz>
            DEPENDS kjson_fuzz
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Running AFL++ fuzzer..."
            USES_TERMINAL
        )
    else()
        message(WARNING "afl-fuzz not found. Fuzzing target will not be available.")
    endif()
endif()

# Output directories
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Include directories
include_directories(include)

# Find Ragel
find_program(RAGEL_EXECUTABLE ragel)
if(NOT RAGEL_EXECUTABLE)
    message(FATAL_ERROR "Ragel not found")
endif()

# Keep backend comparisons in their own build trees.
set(KJSON_RAGEL_BACKEND "G2" CACHE STRING "Ragel code generator")
set_property(CACHE KJSON_RAGEL_BACKEND PROPERTY STRINGS G2 T1)
if(NOT KJSON_RAGEL_BACKEND MATCHES "^(G2|T1)$")
    message(FATAL_ERROR "KJSON_RAGEL_BACKEND must be G2 or T1")
endif()
set(C_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/kjson-${KJSON_RAGEL_BACKEND}.c")
add_custom_command(
    OUTPUT ${C_GENERATED}
    COMMAND ${RAGEL_EXECUTABLE} -${KJSON_RAGEL_BACKEND} -o ${C_GENERATED} src/kjson.rl
    DEPENDS src/kjson.rl
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    VERBATIM
)
add_library(kjson ${C_GENERATED})
target_include_directories(kjson PRIVATE src)
set(KJSON_STRING_SCAN "auto" CACHE STRING "Bounded quoted-string scanner")
set_property(CACHE KJSON_STRING_SCAN PROPERTY STRINGS auto portable scalar)
if(KJSON_STRING_SCAN STREQUAL "portable")
    target_compile_definitions(kjson PRIVATE KJSON_SCAN_MODE=1)
elseif(KJSON_STRING_SCAN STREQUAL "scalar")
    target_compile_definitions(kjson PRIVATE KJSON_SCAN_MODE=0)
elseif(NOT KJSON_STRING_SCAN STREQUAL "auto")
    message(FATAL_ERROR "KJSON_STRING_SCAN must be auto, portable or scalar")
endif()

if(ENABLE_BENCHMARKS)
    find_path(YAJL_INCLUDE_DIR yajl/yajl_parse.h)
    find_library(YAJL_LIBRARY NAMES yajl)
    if(NOT YAJL_INCLUDE_DIR OR NOT YAJL_LIBRARY)
        message(FATAL_ERROR "The benchmark requires YAJL 2 development headers and library")
    endif()
    add_executable(kjson_bench_yajl bench/bench_yajl.c)
    target_include_directories(kjson_bench_yajl PRIVATE ${YAJL_INCLUDE_DIR})
    target_link_libraries(kjson_bench_yajl PRIVATE kjson ${YAJL_LIBRARY})
endif()

# Add CLI tool
add_executable(kjson_cli src/cli.c)
target_link_libraries(kjson_cli kjson)
set_target_properties(kjson_cli PROPERTIES OUTPUT_NAME kjson)

# Installation
include(GNUInstallDirs)

configure_file(kjson.pc.in kjson.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kjson.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

install(TARGETS kjson kjson_cli
    EXPORT kjsonTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES include/kjson.h include/kjson_stream.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Testing
include(CTest)
if(BUILD_TESTING)
    find_package(cmocka REQUIRED)

    if(NOT CMOCKA_LIBRARIES)
        set(CMOCKA_LIBRARIES cmocka)
    endif()
    foreach(test_name IN ITEMS test_basic test_standard test_json5 test_comprehensive
                               test_optimizations test_max_depth)
        add_executable(${test_name} test/${test_name}.c)
        if(NOT test_name STREQUAL "test_basic")
            target_sources(${test_name} PRIVATE test/test_utils.c)
        endif()
        target_link_libraries(${test_name} PRIVATE kjson ${CMOCKA_LIBRARIES})
        if(CMOCKA_INCLUDE_DIR)
            target_include_directories(${test_name} PRIVATE ${CMOCKA_INCLUDE_DIR})
        endif()
        add_test(NAME ${test_name} COMMAND ${test_name})
    endforeach()

    add_executable(test_stream test/test_stream.c)
    target_link_libraries(test_stream kjson)
    add_test(NAME test_stream COMMAND test_stream)
    find_package(Threads)
    if(CMAKE_USE_PTHREADS_INIT)
        target_compile_definitions(test_stream PRIVATE KJSON_TEST_PTHREAD)
        target_link_libraries(test_stream Threads::Threads)
    endif()

    add_executable(test_jsonsuite test/test_jsonsuite.c)
    target_link_libraries(test_jsonsuite PRIVATE kjson)
    set(corpus "${CMAKE_CURRENT_SOURCE_DIR}/test/data/JSONTestSuite")
    file(GLOB fixtures RELATIVE "${corpus}"
         "${corpus}/test_parsing/*.json" "${corpus}/test_transform/*.json")
    list(LENGTH fixtures fixture_count)
    if(NOT fixture_count EQUAL 340)
        message(FATAL_ERROR "Expected 340 JSONTestSuite fixtures, found ${fixture_count}")
    endif()
    foreach(fixture IN LISTS fixtures)
        if(fixture MATCHES "^test_parsing/y_")
            set(expected accept)
        elseif(fixture MATCHES "^test_parsing/n_")
            set(expected reject)
        elseif(fixture MATCHES "^test_parsing/i_" OR fixture MATCHES "^test_transform/")
            set(expected either)
        else()
            message(FATAL_ERROR "Unrecognized JSONTestSuite fixture: ${fixture}")
        endif()
        # Keep test names readable with older CMake versions that treat '#' as a comment.
        string(REPLACE "#" "hash" test_id "JSONTestSuite/${fixture}")
        add_test(NAME "${test_id}" COMMAND test_jsonsuite "${expected}" "${fixture}")
        set_tests_properties("${test_id}" PROPERTIES
            WORKING_DIRECTORY "${corpus}" LABELS JSONTestSuite TIMEOUT 5)
    endforeach()
endif()
