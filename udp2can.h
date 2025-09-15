#ifndef _UDP2CAN_H_
#define _UDP2CAN_H_
#include <stddef.h>
#include <stdint.h>
#include <sys/time.h>
// #include "kbsp.h"
#include <stdio.h>

#define MAX_UDP_PACKET_SIZE    65535    // 最大UDP包大小
#define MAX_CAN_PAYLOAD        6       // 每个CAN帧能承载的UDP数据量(8-2=5字节)，第0帧不负载任何数据。
#define MAX_RETRIES            3       // 最大重试次数
#define ACK_TIMEOUT_MS         1000    // ACK超时时间(毫秒)
#define MAX_FRAME_COUNT   		2 + MAX_UDP_PACKET_SIZE/6 +1

// 定义 CAN接口
#define CAN_INTERFACE 1
// 定义 UDP 端口
#define UDP_PORT 11118
#define printk printf
// #define uint8_t UINT8
// #define uint16_t UINT16
// #define uint32_t UINT32
// #define uint64_t UINT64


# define  T_UBYTE uint8_t
# define  T_UWORD uint16_t
#define UINT8 uint8_t
#define T_BOOL int

typedef struct can{
    T_UBYTE format;    //帧格式,BIT0：1表示扩展帧，0表示标准帧，BIT1：0表示数据帧，1表示远程帧
    T_UWORD id;        //帧ID
    T_UBYTE length;    //数据长度
    T_UBYTE data[8];   //帧数据
}T_CAN_DFRAME;

// T_BOOL kbspRawCanInit(UINT8 devNum,T_UWORD baud);
T_BOOL kbspRawCanSend(UINT8 devNum,T_CAN_DFRAME *canData);
T_BOOL kbspRawCanRecv(UINT8 devNum,T_CAN_DFRAME *canData);

/// CAN 帧结构
//typedef struct can_frame {
//    uint8_t can_dlc;
//    uint8_t data[8]; // 数据
//    uint8_t can_id;
//} can_frame;



/// 分片协议头结构(占用CAN数据帧的前3个字节)
typedef struct {
    uint16_t current_frame;  // 当前帧序号(从0开始) //
    // uint16_t total_frames;   // 第0帧 用两个字节表示 数据总帧数； 再用两个字节存储 校验和 // 最后一帧, 两个字节 给出数据的长度
} __attribute__((packed)) can_udp_header_t; // FF 开头 表示 ACK帧 最后两个字节表示当前需要的帧号// 如果最后两位 是FF，则意味着需要重传整个包


/*
 * 设备上只能利用循环
 * 1. 开始发送循环
 * 2. 每次发送帧后进入接收ACK帧循环
 * 3. 接收到ACK帧后，解析
 * 4. 解析有几种情况
 *      4.1 正常+1
 *      4.2 结束
 *      4.3
 *
 */

/// 发送包的状态结构
typedef struct {
    int active;
    uint8_t packet_id; // 包ID
    uint8_t* udp_data; // 包数据
    size_t data_len; // 包数据长度
    uint16_t total_frames; // 包总帧数
    uint8_t retry_count; // 重试次数
    uint16_t send_start_frame_no; // 需要发送的帧/当前已经接收到的ACK携带帧号 - 1，默认是0// 如果接收到的ACK帧的帧号 - 1 == 需要发送的帧，send_start_frame_no ++
    uint16_t remaining; // 剩余字节数量
    uint8_t quick_retry_count;// 快速重传计数
    //    struct timeval last_send_time; // 最后一次发送时间
    int acked; // 是否已确认
} packet_state_t;


/// 接收重组缓冲区结构
typedef struct {
    int active;
    int done;
    uint8_t packet_id;
    uint16_t total_frames;
    uint16_t data_len;
    uint8_t received_frames_bitmap[MAX_FRAME_COUNT/8+1];// 最多支持8192帧
    uint16_t received_frames_count;
    uint8_t data_buffer[MAX_FRAME_COUNT * 11];
    uint16_t checksum;
    uint16_t last_checked_frame;
    //    struct timeval last_receive_time;
} reassembly_buffer_t;

extern packet_state_t buff_packet_states[1];
extern reassembly_buffer_t buff_reassembly_buffers[1];
// static  packet_state_t* packet_states[1];
// static  reassembly_buffer_t* reassembly_buffers[1];

/// CAN 通讯接口
/// UDP 通讯接口


///发送UDP包的所有分片, 初始化
///int send_udp_packet_over_can(uint8_t* data, size_t len, int pkg_idx);
int send_udp_packet_over_can(uint8_t* data, size_t len);
/// 发送一个包的所有分片
int send_packet_frames(packet_state_t* pkt_state);
void send_data_buffer(uint8_t* data, uint16_t data_len);
// 处理数据帧，更新状态
void process_data_frame(uint8_t* can_frame_data);
// 构造ACK帧
void construct_ack_frame(uint8_t* can_frame_data, uint8_t packet_id);
// 发送ACK帧
void send_ack_frame(uint16_t frame_id);

// 处理ACK帧
void process_ack_frame(uint8_t* can_frame_data);


// 处理接收到的CAN 数据帧 第一个字节为FF 表示是ACK；ACK的第二字节如果是FF，表示 接收到的包错误，请求重传
void process_can_frame(uint8_t* can_frame_data);
// 发送端检测超时，并重传
void check_timeouts_and_retransmit(packet_state_t** pkt_states);
// 接收端超时，丢弃数据
void cleanup_timed_out_buffers(reassembly_buffer_t** reassembly_buffers);

uint16_t calculate_checksum(const void *data, size_t length);
int verify_checksum(const void *data, size_t length);
uint16_t crc16(const uint8_t* data, size_t length);
int verify_crc16(const void *data, size_t length);

int main_loop_with_select();
#endif // _UDP2CAN_H_
