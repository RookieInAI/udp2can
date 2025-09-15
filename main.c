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


int main() {
    main_loop_with_select();
 return 0;
 // 初始化缓冲区、初始化socket
 // init_socket_1();
 // init_socket_2();
 //
 // RingBuffer_Init(&buffer1.tx_buffer);
 // RingBuffer_Init(&buffer1.rx_buffer);
 // RingBuffer_Init(&buffer2.tx_buffer);
 // RingBuffer_Init(&buffer2.rx_buffer);
 //
 // printf("main Address of sockfd_1: %p\n", &sockfd_1);
 // printf("main Address of buffer1: %p\n", &buffer1);
 //
 // // 多线程 4个 分别执行 task a b c d
 // thrd_t thread_a, thread_b, thread_c, thread_d;
 // thrd_create(&thread_a, task_a, NULL);
 // thrd_create(&thread_b, task_b, NULL);
 // thrd_create(&thread_c, task_c, NULL);
 // thrd_create(&thread_d, task_d, NULL);
 //
 // // 运行
 // thrd_join(thread_a, NULL);
 // thrd_join(thread_b, NULL);
 // thrd_join(thread_c, NULL);
 // thrd_join(thread_d, NULL);
}

