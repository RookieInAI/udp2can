cmake_minimum_required(VERSION 3.2.0)
project(udp2can C)

set(CMAKE_C_STANDARD 11)

add_library(udp2can STATIC udp2can.c test_with_device.c
		sender.c
		receiver.c)


add_library(udp2can_mock STATIC udp2can.c test_mock_device.c
		sender.c
		receiver.c)


add_executable(test main.c)
add_executable(test_mock main.c)

target_link_libraries(test udp2can)
target_link_libraries(test_mock udp2can_mock)

