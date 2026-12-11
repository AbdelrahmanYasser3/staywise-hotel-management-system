
cmake_minimum_required(VERSION 3.21)

project(hotel_management_database_connection LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(libpqxx CONFIG REQUIRED)
find_package(Drogon CONFIG REQUIRED)
find_package(unofficial-argon2 CONFIG REQUIRED)
find_package(jwt-cpp CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

add_library(hotel_database
    src/database/connection.cpp
    src/database/repositories.cpp
)

target_include_directories(hotel_database PUBLIC include)
target_compile_features(hotel_database PUBLIC cxx_std_20)
target_link_libraries(hotel_database PUBLIC libpqxx::pqxx)
set_target_properties(hotel_database PROPERTIES CXX_EXTENSIONS OFF)

add_executable(hotel_db_connection src/main.cpp)
target_link_libraries(hotel_db_connection PRIVATE hotel_database)

add_executable(hotel_db_crud_smoke tests/database_crud_smoke.cpp)
target_link_libraries(hotel_db_crud_smoke PRIVATE hotel_database)
set_target_properties(hotel_db_connection hotel_db_crud_smoke PROPERTIES CXX_EXTENSIONS OFF)

add_library(hotel_api_core
    src/api/config.cpp
    src/api/auth.cpp
    src/api/auth_middleware.cpp
    src/api/database_executor.cpp
    src/api/dtos.cpp
    src/api/services.cpp
    src/api/controllers.cpp
)

target_include_directories(hotel_api_core PUBLIC include)
target_compile_features(hotel_api_core PUBLIC cxx_std_20)
target_link_libraries(hotel_api_core
    PUBLIC
        hotel_database
        Drogon::Drogon
        unofficial::argon2::libargon2
        jwt-cpp::jwt-cpp
        OpenSSL::Crypto
)
set_target_properties(hotel_api_core PROPERTIES CXX_EXTENSIONS OFF)

add_executable(hotel_api_server src/api_main.cpp)
target_link_libraries(hotel_api_server PRIVATE hotel_api_core)
set_target_properties(hotel_api_server PROPERTIES CXX_EXTENSIONS OFF)

add_executable(hotel_admin_provision src/admin_provision.cpp)
target_link_libraries(hotel_admin_provision PRIVATE hotel_api_core)
set_target_properties(hotel_admin_provision PROPERTIES CXX_EXTENSIONS OFF)

add_executable(hotel_api_unit_tests tests/api_unit_tests.cpp)
target_link_libraries(hotel_api_unit_tests PRIVATE hotel_api_core)
set_target_properties(hotel_api_unit_tests PROPERTIES CXX_EXTENSIONS OFF)

enable_testing()
add_test(NAME hotel_api_unit_tests COMMAND hotel_api_unit_tests)

if(MSVC)
    target_compile_options(hotel_database PRIVATE /W4 /permissive-)
    target_compile_options(hotel_db_connection PRIVATE /W4 /permissive-)
    target_compile_options(hotel_db_crud_smoke PRIVATE /W4 /permissive-)
    target_compile_options(hotel_api_core PRIVATE /W4 /permissive-)
    target_compile_options(hotel_api_server PRIVATE /W4 /permissive-)
    target_compile_options(hotel_admin_provision PRIVATE /W4 /permissive-)
    target_compile_options(hotel_api_unit_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(hotel_database PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_db_connection PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_db_crud_smoke PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_api_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_api_server PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_admin_provision PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(hotel_api_unit_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
