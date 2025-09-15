cmake_minimum_required(VERSION 3.5.0)
project(udp2can C)

set(CMAKE_C_STANDARD 11)

add_library(udp2can STATIC udp2can.c test_with_device.c
		sender.c
		receiver.c)


add_executable(test main.c)

target_link_libraries(test udp2can)


