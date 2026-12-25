cmake_minimum_required(VERSION 3.13)

if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

project(SingleWireAnalyzer LANGUAGES CXX)

option(BUILD_ANALYZER_PLUGIN "Build Saleae Logic 2 Analyzer plugin" ON)
option(BUILD_TESTS "Build standalone C++ unit tests" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.14" CACHE STRING "Minimum supported macOS version" FORCE)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(BUILD_ANALYZER_PLUGIN)
    add_definitions(-DLOGIC2)

    set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)
    include(ExternalAnalyzerSDK)

    # Restore C++17 after ExternalAnalyzerSDK
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    set(SOURCES
        src/SingleWireDecoder.cpp
        src/SingleWireDecoder.h
        src/SingleWireAnalyzer.cpp
        src/SingleWireAnalyzer.h
        src/SingleWireAnalyzerResults.cpp
        src/SingleWireAnalyzerResults.h
        src/SingleWireAnalyzerSettings.cpp
        src/SingleWireAnalyzerSettings.h
        src/SingleWireSimulationDataGenerator.cpp
        src/SingleWireSimulationDataGenerator.h
    )

    add_analyzer_plugin(${PROJECT_NAME} SOURCES ${SOURCES})

    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /W3)
        target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
    endif()
endif()

if(BUILD_TESTS)
    enable_testing()
    add_executable(test_single_wire_decoder
        tests/test_decoder.cpp
        src/SingleWireDecoder.cpp
        src/SingleWireDecoder.h
    )
    target_include_directories(test_single_wire_decoder PRIVATE ${PROJECT_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(test_single_wire_decoder PRIVATE /W3)
        target_compile_definitions(test_single_wire_decoder PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(test_single_wire_decoder PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME SingleWireDecoderTests COMMAND test_single_wire_decoder)
endif()
