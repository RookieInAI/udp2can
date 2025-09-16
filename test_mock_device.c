//
// Created by rooki on 2025/9/15.
//
#include <sys/socket.h>
#include <string.h>
#include <stdio.h>
#include <memory.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "udp2can.h"


// 1个 socket
int sockfd_1;
uint8_t udp_buffer[MAX_UDP_PACKET_SIZE];


// 需要通信的两个机器:本机\设备
typedef struct {
    char* ip;
    int port;
} Machine;

// Machine local_machine[2]={
//     {"10.3.1.132", 36572},
//     {"127.0.0.1", 11120}
// };

Machine local_machine[2]={
    {"127.0.0.1", 11118},
    {"127.0.0.1", 11118}
};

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
    int port = 11121;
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
    int res = recvfrom(sockfd, canData->data, 8, MSG_DONTWAIT, (struct sockaddr*)&addr, &addrlen);
    // 如果ip port 不符合 返回 0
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


int main_loop_with_select() {
    init_server();
    T_CAN_DFRAME canData;
    while (1) {
        if (kbspRawCanRecv(0, &canData) > 0) {
           process_data_frame(canData.data);
        }
        if (buff_reassembly_buffers->done) {
            send_udp_packet_over_can(buff_reassembly_buffers->data_buffer, buff_reassembly_buffers->data_len);
            buff_reassembly_buffers->done = 0;
        }
    }
    return 0;
}


