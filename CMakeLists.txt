cmake_minimum_required(VERSION 3.15)
project(order_book CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# 开启警告，帮助你养成好习惯
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# 主程序
add_executable(order_book main.cpp)

# 测试程序
add_executable(run_tests tests/test_orderbook.cpp)

enable_testing()
add_test(NAME orderbook_tests COMMAND run_tests)
