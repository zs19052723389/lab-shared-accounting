cmake_minimum_required(VERSION 3.16)
project(shared_accounting CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
  add_compile_options(/utf-8 /W4)
else()
  add_compile_options(-Wall -Wextra -pedantic)
endif()

# 所有源文件平铺在项目根目录。
set(APP_SOURCES
    model.cpp
    util.cpp
    sha256.cpp
    password.cpp
    repository.cpp
    log_service.cpp
    auth_service.cpp
    ledger_service.cpp
    record_service.cpp
    query_service.cpp
    budget_service.cpp
    settlement_service.cpp
    console_ui.cpp
    demo.cpp
    main.cpp
)

add_executable(accounting ${APP_SOURCES})

add_executable(accounting_tests
    model.cpp
    util.cpp
    sha256.cpp
    password.cpp
    repository.cpp
    log_service.cpp
    auth_service.cpp
    ledger_service.cpp
    record_service.cpp
    query_service.cpp
    budget_service.cpp
    settlement_service.cpp
    test_main.cpp
)
