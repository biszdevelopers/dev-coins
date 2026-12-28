cmake_minimum_required(VERSION 3.24)

project(dcms VERSION 0.5.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(DCMS_BUILD_TESTS "Build the C++ test suite" ON)
option(DCMS_FETCH_DROGON "Fetch Drogon when it is not installed" ON)
option(DCMS_DROGON_TLS "Enable TLS in the fetched Drogon/trantor build" ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

if(MINGW AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    # shortcut: winpthreads std::shared_mutex returns EINVAL under -O0 on MSYS2; remove when fixed upstream.
    add_compile_options(-Og)
endif()

include(FetchContent)

find_package(Drogon CONFIG QUIET)
if(NOT Drogon_FOUND AND DCMS_FETCH_DROGON)
    set(BUILD_POSTGRESQL ON CACHE BOOL "" FORCE)
    set(BUILD_SQLITE ON CACHE BOOL "" FORCE)
    set(BUILD_MYSQL OFF CACHE BOOL "" FORCE)
    set(BUILD_REDIS OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_CTL OFF CACHE BOOL "" FORCE)
    set(BUILD_DROGON_SHARED OFF CACHE BOOL "" FORCE)
    set(USE_SUBMODULE ON CACHE BOOL "" FORCE)
    if(NOT DCMS_DROGON_TLS)
        # The application terminates TLS at the reverse proxy. Disabling the
        # provider also avoids trantor's incompatibility with OpenSSL 4.
        set(TRANTOR_USE_TLS "none" CACHE STRING "" FORCE)
    endif()
    FetchContent_Declare(
        drogon
        GIT_REPOSITORY https://github.com/drogonframework/drogon.git
        GIT_TAG v1.9.9
        GIT_SHALLOW TRUE
        GIT_SUBMODULES "trantor"
        GIT_SUBMODULES_RECURSE FALSE
    )
    FetchContent_MakeAvailable(drogon)
endif()

find_package(OpenSSL REQUIRED)
find_package(PostgreSQL REQUIRED)
find_package(SQLite3 REQUIRED)
if(TARGET SQLite3::SQLite3)
    set(DCMS_SQLITE_TARGET SQLite3::SQLite3)
elseif(TARGET SQLite::SQLite3)
    set(DCMS_SQLITE_TARGET SQLite::SQLite3)
else()
    message(FATAL_ERROR "SQLite3 library target was not found")
endif()
find_package(Threads REQUIRED)
find_library(SODIUM_LIBRARY sodium REQUIRED)
find_path(SODIUM_INCLUDE_DIR sodium.h REQUIRED)

file(GLOB_RECURSE DCMS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/server/*.cpp"
)

add_library(dcms_core OBJECT ${DCMS_SOURCES})
target_include_directories(dcms_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/server"
    ${SODIUM_INCLUDE_DIR}
)
target_link_libraries(dcms_core PUBLIC
    OpenSSL::SSL
    OpenSSL::Crypto
    PostgreSQL::PostgreSQL
    ${DCMS_SQLITE_TARGET}
    Threads::Threads
    ${SODIUM_LIBRARY}
)

if(TARGET Drogon::Drogon)
    set(DCMS_DROGON_TARGET Drogon::Drogon)
elseif(TARGET drogon)
    set(DCMS_DROGON_TARGET drogon)
else()
    message(FATAL_ERROR "Drogon target was not found")
endif()
target_link_libraries(dcms_core PUBLIC ${DCMS_DROGON_TARGET})

add_executable(dcms-server apps/server/main.cpp)
target_link_libraries(dcms-server PRIVATE dcms_core)

file(GLOB_RECURSE DCMS_SIM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/simulations/*.cpp"
)
add_executable(dcms-sim ${DCMS_SIM_SOURCES})
target_link_libraries(dcms-sim PRIVATE dcms_core)

if(DCMS_BUILD_TESTS)
    enable_testing()
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googletest)

    file(GLOB_RECURSE DCMS_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/*.cpp"
    )
    add_executable(dcms-tests ${DCMS_TEST_SOURCES})
    target_link_libraries(dcms-tests PRIVATE dcms_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(dcms-tests DISCOVERY_TIMEOUT 30)

    # Domain-only tests stay buildable while HTTP/controller work is in flight.
    file(GLOB_RECURSE DCMS_DOMAIN_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/server/domain/*.cpp"
    )
    file(GLOB DCMS_DOMAIN_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/domain_*.cpp"
    )
    add_executable(dcms-domain-tests ${DCMS_DOMAIN_SOURCES} ${DCMS_DOMAIN_TEST_SOURCES})
    target_include_directories(dcms-domain-tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server"
    )
    target_link_libraries(dcms-domain-tests PRIVATE ${DCMS_DROGON_TARGET} GTest::gtest_main)
    gtest_discover_tests(dcms-domain-tests DISCOVERY_TIMEOUT 30)

    add_executable(dcms-fuzz-money
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz/fuzz_money_driver.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/server/domain/common/Money.cpp"
    )
    target_include_directories(dcms-fuzz-money PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/server"
    )
    add_test(NAME money_fuzz_driver COMMAND dcms-fuzz-money 200000)
endif()

install(TARGETS dcms-server RUNTIME DESTINATION bin COMPONENT dcms)
install(DIRECTORY database/migrations-postgres/ DESTINATION share/dcms/migrations-postgres COMPONENT dcms)
install(DIRECTORY database/migrations-sqlite/ DESTINATION share/dcms/migrations-sqlite COMPONENT dcms)
install(DIRECTORY frontend/public/ DESTINATION share/dcms/frontend COMPONENT dcms)
install(DIRECTORY frontend/guide-admin/ DESTINATION share/dcms/guide-admin COMPONENT dcms)
install(DIRECTORY content/ DESTINATION share/dcms/content COMPONENT dcms)
install(FILES scripts/transfer-db.py DESTINATION share/dcms/scripts COMPONENT dcms)

set(CPACK_PACKAGE_NAME "dcms")
set(CPACK_PACKAGE_VENDOR "DCMS contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "Self-hostable educational monetary system")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_COMPONENTS_ALL dcms)
set(CPACK_GENERATOR "TGZ")
set(CPACK_PACKAGE_FILE_NAME "dcms-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
set(CPACK_PRE_BUILD_SCRIPTS
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/PrunePackage.cmake")
include(CPack)
