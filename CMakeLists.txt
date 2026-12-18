cmake_minimum_required(VERSION 3.16)
project(bitcoin_transaction_explorer VERSION 1.0.0 LANGUAGES CXX)

include(CTest)

add_library(bitcoin_transaction
    src/hex_utils.cpp
    src/transaction.cpp
    src/transaction_reader.cpp
)
target_include_directories(bitcoin_transaction PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(bitcoin_transaction PUBLIC cxx_std_17)
if(WIN32)
    target_link_libraries(bitcoin_transaction PUBLIC advapi32)
else()
    find_package(OpenSSL 1.1.1 REQUIRED COMPONENTS Crypto)
    target_link_libraries(bitcoin_transaction PUBLIC OpenSSL::Crypto)
endif()

if(MSVC)
    target_compile_options(bitcoin_transaction PRIVATE /W4 /permissive-)
else()
    target_compile_options(bitcoin_transaction PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

add_executable(bitcoin-explorer src/main.cpp)
target_link_libraries(bitcoin-explorer PRIVATE bitcoin_transaction)
if(MSVC)
    target_compile_options(bitcoin-explorer PRIVATE /W4 /permissive-)
else()
    target_compile_options(bitcoin-explorer PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
endif()

if(BUILD_TESTING)
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v2.13.10
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(bitcoin_transaction_tests
        tests/test_main.cpp
        tests/test_parser.cpp
        tests/test_transaction.cpp
    )
    target_link_libraries(bitcoin_transaction_tests
        PRIVATE bitcoin_transaction Catch2::Catch2
    )
    if(MSVC)
        target_compile_options(bitcoin_transaction_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(bitcoin_transaction_tests PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    endif()
    add_test(NAME bitcoin_transaction_tests COMMAND bitcoin_transaction_tests)
endif()
