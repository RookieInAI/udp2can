//
// Created by rooki on 2025/9/14.
//

// socket 通讯的头文件 windows
#include <sys/socket.h>
#include <string.h>
#include <stdio.h>
#include <memory.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "udp2can.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int rand_range(int min, int max) {
    return rand() % (max - min + 1) + min;
}

// 1个 socket
int sockfd_1;
uint8_t udp_buffer[MAX_UDP_PACKET_SIZE];


// 需要通信的两个机器:本机\设备
typedef struct {
    char* ip;
    int port;
} Machine;

Machine local_machine[2]={
    {"10.3.1.132", 36572},
    {"127.0.0.1", 11120}
};

// Machine local_machine[2]={
//     {"127.0.0.1", 11121},
//     {"127.0.0.1", 11120}
// };


// 打印 socket 当前绑定的 IP 和端口
void print_bound_address(int sockfd) {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);

    if (getsockname(sockfd, (struct sockaddr*)&addr, &len) < 0) {
        perror("getsockname failed");
        return;
    }

    printf("Bound IP: %s\n", inet_ntoa(addr.sin_addr));
    printf("Bound Port: %d\n", ntohs(addr.sin_port));
}

int init_server() {
    int port = 11118;
    sockfd_1= socket(AF_INET, SOCK_DGRAM, 0);

    // 3. 设置地址结构（服务器或客户端）
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY; // 绑定所有网卡
    server_addr.sin_port = htons(port); // 指定端口号

    if (bind(sockfd_1, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(sockfd_1);
        return -1;
    }
    //printf("Server socket created on port %d\n", port);
    // 刷新到终端
    fflush(stdout);
    return sockfd_1;
}


// 接口
// 向 PC 发送 数据
// 向设备发送帧  kbspRawCanSend
T_BOOL kbspRawCanSend(UINT8 devNum, T_CAN_DFRAME *canData) {
    // 模拟丢包率 百分之10的概率
    // int rand_num = rand_range(0, 100);
    // if (rand_num < 10) {
    //     printf("模拟丢包\n");
    //     if (canData->data[0] == 0xFF) {
    //         printf("先不丢 ACK帧\n");
    //     }
    //     else {
    //         return 0;
    //     }
    // }
    // 根据设备号向 指定ip 发送数据
    int sockfd = sockfd_1;
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(local_machine[devNum].ip);
    addr.sin_port = htons(local_machine[devNum].port);
    int res = sendto(sockfd, canData->data, 8, 0, (struct sockaddr*)&addr, sizeof(addr));
    return res;
}



// 读取设备帧
// 注意设备帧数据 一定是8字节
T_BOOL kbspRawCanRecv(UINT8 devNum,T_CAN_DFRAME *canData) {
    // 根据设备号向 指定ip 端口发送的数
    int sockfd = sockfd_1;
    struct sockaddr_in addr;
    // addr.sin_family = AF_INET;
    // addr.sin_addr.s_addr = inet_addr(local_machine[devNum].ip);
    // addr.sin_port = htons(local_machine[devNum].port);
    socklen_t addrlen = sizeof(addr);
    // int res = recvfrom(sockfd, canData->data, 8, 0, (struct sockaddr*)&addr, &addrlen);
    // 改为非阻塞 接收
    int res = recvfrom(sockfd, canData->data, 8, MSG_DONTWAIT, (struct sockaddr*)&addr, &addrlen);

    return res;
}



int udp_send_PC(uint8_t* data, size_t len) {
    // 向 PC 发送数据
    int sockfd = sockfd_1;
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(local_machine[1].ip);
    addr.sin_port = htons(local_machine[1].port);
    int res = sendto(sockfd, data, len, 0, (struct sockaddr*)&addr, sizeof(addr));
    return res;
}

// 判断 IP 是否匹配
int is_allowed_ip(const char* expected_ip_str, struct sockaddr_in* addr) {
    struct in_addr expected_addr;
    inet_aton(expected_ip_str, &expected_addr);
    return addr->sin_addr.s_addr == expected_addr.s_addr;
}

// 判断 Port 是否匹配
int is_allowed_port(int expected_port, struct sockaddr_in* addr) {
    return ntohs(addr->sin_port) == expected_port;
}

// 基于select 实现循环
// 监听PC信息, 触发后 读取PC信息,然后向设备发送信息,然后循环等待设备确认,确认后回到循环
// 监听设备信息,触发后, 读取设备信息,然后向PC发送信息,然后向设备发送确认信息,然后回到循环
int main_loop_with_select() {
    init_server();
    fd_set read_fds;
    struct timeval tv;
    tv.tv_sec = 10;
    tv.tv_usec = 1000;
    int retry_count = 0;
    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(sockfd_1, &read_fds);
        // printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "等待事件发生\n");
        int res = select(sockfd_1 + 1, &read_fds, NULL, NULL, NULL);
        // printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "事件发生\n");
        if (res < 0) {
            perror("select");
            break;
        }
        if (FD_ISSET(sockfd_1, &read_fds)) {
            struct sockaddr_in src_addr;
            socklen_t addrlen = sizeof(src_addr);
            ssize_t n = recvfrom(sockfd_1, udp_buffer, MAX_UDP_PACKET_SIZE, 0,
                                 (struct sockaddr*)&src_addr, &addrlen);

            if (n <= 0) continue;

            char src_ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &src_addr.sin_addr, src_ip, INET_ADDRSTRLEN);
            int src_port = ntohs(src_addr.sin_port);

            printk("%s %d Received %zd bytes from %s:%d\n", __func__, __LINE__, n, src_ip, src_port);
            T_CAN_DFRAME canData;

            // === 情况1：来自设备（IP=10.3.1.132），数据长度为8字节 CAN帧 ===
            // if (is_allowed_ip("10.3.1.132", &src_addr) ) {
            if (is_allowed_port(36572, &src_addr) ) {
                printk("%s %d Device data received len: %ld\n", __func__, __LINE__, n);
                // memcpy(canData.data, udp_buffer, sizeof(canData));
                // 打印 数据
                int i;
                for(i = 0; i < n; i++)
                {
                    printk("%02x ", udp_buffer[i]);
                }
                printk("\n");

                // 每8个字节处理一次
                i = 0;
                while (i< n) {
                    if (buff_packet_states[0].active) {
                        // 处理数据
                        printk("%s %d 处理ACK帧\n", __func__, __LINE__);
                        process_ack_frame(udp_buffer + i);
                    }
                    else {
                        // 处理数据
                        printk("%s %d 处理数据帧\n", __func__, __LINE__);
                        process_data_frame(udp_buffer + i);
                    }
                    i += 8;
                }
                // 转发给 PC
                if (buff_reassembly_buffers->done) {
                    udp_send_PC(buff_reassembly_buffers->data_buffer, buff_reassembly_buffers->data_len);
                    buff_reassembly_buffers->done = 0;
                }
            }

            // === 情况2：来自 PC（IP=127.0.0.1），任意长度 ===
            // else if (is_allowed_ip("192.168.1.159", &src_addr)) {
            else if (is_allowed_port(11120, &src_addr)){
                printk("%s %d PC command received (%zd bytes)\n", __func__, __LINE__, n);
                send_udp_packet_over_can(udp_buffer, n);  // 发送给设备
            }

            // === 情况3：非法 IP ===
            else {
                printk("%s %d Ignored packet from unauthorized source: %s:%d\n",
                       __func__, __LINE__, src_ip, src_port);
            }
        }

    }
    return 0;
}








