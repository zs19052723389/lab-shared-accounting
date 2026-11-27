cmake_minimum_required(VERSION 3.16)
project(shared_accounting CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
  add_compile_options(/utf-8 /W4)
else()
  add_compile_options(-Wall -Wextra -pedantic)
endif()

set(APP_SOURCES
    src/model.cpp
    src/util.cpp
    src/sha256.cpp
    src/password.cpp
    src/repository.cpp
    src/log_service.cpp
    src/auth_service.cpp
    src/ledger_service.cpp
    src/record_service.cpp
    src/query_service.cpp
    src/budget_service.cpp
    src/settlement_service.cpp
    src/console_ui.cpp
    src/demo.cpp
    src/main.cpp
)

add_executable(accounting ${APP_SOURCES})
target_include_directories(accounting PRIVATE include)

add_executable(accounting_tests
    src/model.cpp
    src/util.cpp
    src/sha256.cpp
    src/password.cpp
    src/repository.cpp
    src/log_service.cpp
    src/auth_service.cpp
    src/ledger_service.cpp
    src/record_service.cpp
    src/query_service.cpp
    src/budget_service.cpp
    src/settlement_service.cpp
    tests/test_main.cpp
)
target_include_directories(accounting_tests PRIVATE include)
