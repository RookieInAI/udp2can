//#include "IcdFl.h"

//No More
#include "udp2can.h"
#include <stdio.h>
#include <stdlib.h>
#include <memory.h>



// 发送UDP包的所有分片
int send_udp_packet_over_can(uint8_t* data, size_t len) {
    if (len > MAX_UDP_PACKET_SIZE) {
    	printk("%s %d %s\n", __func__, __LINE__, "数据超出最大长度限制，不予发送");
        return -1;
    }

    // 计算需要多少CAN帧
    uint8_t total_frames = (len + MAX_CAN_PAYLOAD - 1) / MAX_CAN_PAYLOAD + 2;// +头帧和尾帧
    printk("%s %d %s\n", __func__, __LINE__, "完成总帧数计算");
    // 分配并初始化发包状态
    packet_state_t* pkt_state = buff_packet_states;
    memset(pkt_state, 0, sizeof(packet_state_t));
    pkt_state->active = 1;
    printk("%s %d %s\n", __func__, __LINE__, "重置发送器，并激活发送器");
    pkt_state->udp_data = data;

    memcpy(pkt_state->udp_data, data, len);
    pkt_state->data_len = len;
    pkt_state->total_frames = total_frames;
    pkt_state->retry_count = 0;
    pkt_state->acked = 0;
    printk("%s %d %s\n", __func__, __LINE__, "拷贝数据至发送区，准备发送");

    return send_packet_frames(pkt_state);
}


void send_frame_i(packet_state_t* pkt_state, int i)
{
	T_CAN_DFRAME frame;
	can_udp_header_t* header = (can_udp_header_t*)frame.data;
	uint8_t* data_ptr = pkt_state->udp_data;
	// size_t remaining = pkt_state->data_len;

	frame.format = 1;
	frame.id = 1;
	frame.length = 8;// 总是使用8字节数据长度

	header->current_frame = i;
	if (i ==0) {
		memset(frame.data + sizeof(can_udp_header_t), 0, 8 - sizeof(can_udp_header_t));
		memcpy(frame.data + sizeof(can_udp_header_t), &(pkt_state->total_frames), 2);

		// 根据data_ptr 计算 checksum
		// uint16_t check_sum = calculate_checksum(data_ptr, remaining);
		uint16_t crc = crc16(data_ptr, pkt_state->remaining);
		memcpy(frame.data + sizeof(can_udp_header_t) + 2, &crc, 2);
		printk("%s %d 首帧填充总帧数为：%d\n", __func__, __LINE__, pkt_state->total_frames);
	}
	else if (i == pkt_state->total_frames - 1) {
		// 最后一帧
		memset(frame.data + sizeof(can_udp_header_t), 0, 8 - sizeof(can_udp_header_t));
		printk("%s %d 尾帧填充数据长度为：%llu\n", __func__, __LINE__, pkt_state->data_len);
		uint16_t data_len = pkt_state->data_len;
		memcpy(frame.data + sizeof(can_udp_header_t), &data_len, 2);
	}
	else {
		// 计算本次发送的数据量
		size_t chunk_size = (pkt_state->remaining > MAX_CAN_PAYLOAD) ? MAX_CAN_PAYLOAD : pkt_state->remaining;
		// 复制数据
		memcpy(frame.data + sizeof(can_udp_header_t), data_ptr, chunk_size);

		// 如果数据不足5字节，填充0
		if (chunk_size < MAX_CAN_PAYLOAD) {
			memset(frame.data + sizeof(can_udp_header_t) + chunk_size, 0,
				   MAX_CAN_PAYLOAD - chunk_size);
		}
		// 更新指针和剩余数据量
		data_ptr += chunk_size;
		pkt_state->remaining -= chunk_size;
	}
	printk("%s %d %s  ", __func__, __LINE__, "发送内容：");
	for(int j = 0; j < 8; j++)
	{
		printk("%02x ", frame.data[j]);
	}
	printk("\n");
	// 发送帧
	kbspRawCanSend(0,&frame);
}

// 发送一个包的所有分片
int send_packet_frames(packet_state_t* pkt_state) {

	printk("%s %d 总共需要发送的帧数： %d\n", __func__, __LINE__, pkt_state->total_frames);
	T_CAN_DFRAME frame;
    // 发送所有分片
    int i =0;
    while (i < pkt_state->total_frames) {
    	printk("%s %d 发送进度： %d/%d\n", __func__, __LINE__,i, pkt_state->total_frames);
    	//
    	int window_left = i;
    	int window_right = window_left + 5 > pkt_state->total_frames ? pkt_state->total_frames : window_left + 5;
    	for (int k = window_left; k < window_right; k++)
    	{
    		send_frame_i(pkt_state, k); // 发送缓冲区全部分片
    	}

	    for (int time_count = 0;time_count < 100000;time_count++)
    	{
	    	if (kbspRawCanRecv(0, &frame) != -1)
	    	{
	    		process_ack_frame(frame.data);
	    	}
    		if (pkt_state -> send_start_frame_no = window_right) // 直到接收到 发送的最后一帧的ACK，才算结束
    		{
    			//  接收到了 需要的ACK帧 跳出
    			break;
    		}
    		else
    		{// 没有接收到 需要的ACK帧 可以在这个地方 做一个 快速重传的设计 // 如果重复收到 ACK帧
				if (pkt_state -> quick_retry_count > MAX_RETRIES)
				{
					send_frame_i(pkt_state, pkt_state -> send_start_frame_no);
				}
    		}
    	}
    	i = pkt_state -> send_start_frame_no; // 滑动窗口
    }
    printk("%s %d %s\n", __func__, __LINE__, "发送完成");
    return 0;
}


// 接收到ACK帧后，修改状态
void process_ack_frame(uint8_t* can_frame_data) {
	if (*(uint64_t*)can_frame_data > 0xFFFFFFFFFFFF0000){
		printk("%s %d %s\n", __func__, __LINE__, "接收到ACK，重置发送器");
		// buff_packet_states[0].active = 0;
		// 最后字节是帧号，取出
		uint8_t packet_id = *(uint8_t*)(can_frame_data + 6);
		if (buff_packet_states -> send_start_frame_no == packet_id)
		{
			buff_packet_states -> quick_retry_count ++;
		}
		buff_packet_states -> send_start_frame_no = packet_id;
	}
}


//
//void process_can_frame(uint8_t* can_frame_data) {
//    if (*(uint64_t*)can_frame_data == 0xFFFFFFFFFFFFFFFF){
//        process_ack_frame();
//    }
//    else {
//        process_data_frame((uint8_t*)can_frame_data);
//    }
//}
