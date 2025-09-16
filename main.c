//
// Created by rooki on 2025/9/11.
//
#include "udp2can.h"
#include "stdio.h"
#include <unistd.h>
#include <memory.h>
// #include "ring_buff.h"
// #include "test_with_socket.h"
// windows 多线程库
// #include <windows.h>
#include <threads.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main() {
    srand(time(NULL));
    main_loop_with_select();
 return 0;
}

