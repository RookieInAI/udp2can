//#include "IcdFl.h"

//No More
#include "udp2can.h"
#include <stdio.h>
#include <stdlib.h>
#include <memory.h>

int send_count = 0;

// 发送UDP包的所有分片
int send_udp_packet_over_can(uint8_t* data, size_t len) {
    if (len > MAX_UDP_PACKET_SIZE) {
    	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "数据超出最大长度限制，不予发送");
        return -1;
    }

    // 计算需要多少CAN帧
    uint8_t total_frames = (len + MAX_CAN_PAYLOAD - 1) / MAX_CAN_PAYLOAD + 2;// +头帧和尾帧
    printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "完成总帧数计算");
    // 分配并初始化发包状态
    packet_state_t* pkt_state = buff_packet_states;
    memset(pkt_state, 0, sizeof(packet_state_t));
    pkt_state->active = 1;
    printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "重置发送器，并激活发送器");
    pkt_state->udp_data = data;

    memcpy(pkt_state->udp_data, data, len);
    pkt_state->data_len = len;
	// pkt_state->remaining = pkt_state->data_len;
    pkt_state->total_frames = total_frames;
    pkt_state->remaining_frames = pkt_state->total_frames ;
    pkt_state->retry_count = 0;
    pkt_state->acked = 0;
	pkt_state->active = 1;
    printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "拷贝数据至发送区，准备发送");

    return send_packet_frames(pkt_state);
}



void send_frame_i(packet_state_t* pkt_state, int i) {
	pkt_state->frame_send_counts[i]++;
	T_CAN_DFRAME frame;
	can_udp_header_t* header = (can_udp_header_t*)frame.data;
	// uint8_t* data_ptr = pkt_state->udp_data;

	// 设置CAN帧ID
	// 设置CAN帧ID
	frame.format = 1;
	frame.id = 1;
	frame.length = 8;// 总是使用8字节数据长度

	header->current_frame = i;
	if (i ==0) {
		memset(frame.data + sizeof(can_udp_header_t), 0, 8 - sizeof(can_udp_header_t));
		memcpy(frame.data + sizeof(can_udp_header_t), &(pkt_state->total_frames), 2);

		// 根据data_ptr 计算 checksum
		// uint16_t check_sum = calculate_checksum(data_ptr, remaining);
		uint16_t crc = crc16(pkt_state->udp_data, pkt_state->data_len);
		memcpy(frame.data + sizeof(can_udp_header_t) + 2, &crc, 2);
		printk("%s %s %d 首帧填充总帧数为：%d\n",__time_str__, __func__, __LINE__, pkt_state->total_frames);
	}
	else if (i == pkt_state->total_frames - 1) {
		// 最后一帧
		memset(frame.data + sizeof(can_udp_header_t), 0, 8 - sizeof(can_udp_header_t));
		printk("%s %s %d 尾帧填充数据长度为：%lu\n",__time_str__, __func__, __LINE__, pkt_state->data_len);
		uint16_t data_len = pkt_state->data_len;
		memcpy(frame.data + sizeof(can_udp_header_t), &data_len, 2);
	}
	else {
		// 计算本次发送的数据量
		size_t chunk_size = (i * MAX_CAN_PAYLOAD > pkt_state->data_len) ?  pkt_state->data_len-(i-1)*MAX_CAN_PAYLOAD: MAX_CAN_PAYLOAD;
		// 复制数据
		memcpy(frame.data + sizeof(can_udp_header_t), pkt_state->udp_data + (i-1)*MAX_CAN_PAYLOAD, chunk_size);

		// 如果数据不足5字节，填充0
		if (chunk_size < MAX_CAN_PAYLOAD) {
			memset(frame.data + sizeof(can_udp_header_t) + chunk_size, 0,
				   MAX_CAN_PAYLOAD - chunk_size);
		}
		// 更新指针和剩余数据量
		// data_ptr += chunk_size;
		// pkt_state->remaining -= chunk_size;
	}
	printk("%s %s %d %s  ",__time_str__, __func__, __LINE__, "发送内容：");
	int j;
	for(j = 0; j < 8; j++)
	{
		printk("%02x ", frame.data[j]);
	}
	printk("\n");
	// 发送帧
	kbspRawCanSend(0,&frame);
}


// 发送一个包的所有分片
int send_packet_frames(packet_state_t* pkt_state) {
	T_CAN_DFRAME frame;

	frame.length = 8;// 总是使用8字节数据长度
	printk("%s %s %d 总共需要发送的帧数： %d\n",__time_str__, __func__, __LINE__, pkt_state->total_frames);
    // 发送所有分片
    while (pkt_state->window_left < pkt_state->total_frames && pkt_state->active) {
    	// printk("%s %d 发送进度： %d/%d\n", __func__, __LINE__, pkt_state->window_left, pkt_state->total_frames);
		pkt_state->total_send_count++;
    	int window_size = 5;
    	int window_left = pkt_state->window_left;//11
    	int window_right = window_left + (pkt_state->remaining_frames > window_size ? window_size : pkt_state->remaining_frames);

    	while (window_left < window_right) {
    		send_frame_i(pkt_state, window_left);
    		window_left++;
    	}

    	int j;
    	for (j =0;j<100000000;j++) {
    		if (kbspRawCanRecv(0, &frame) > -1) {
    			// 接收到ACK帧
    			printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "接收到ACK帧");
    			process_ack_frame(frame.data);
    			// 如果说接受完ACK
    			if (pkt_state->window_left >= pkt_state->total_frames) {
    				printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "发送完成");
    				buff_packet_states[0].active = 0;
    				return 0;
    			}
    		}
    		else {
    			continue;
    		}
    		if (buff_packet_states->quick_retry_count > 3) {
    			printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "快速重传计数>3，发送当前窗口");
    			send_frame_i(pkt_state, pkt_state->window_left);
    		}
    	}
    	// if (j == 10000) {
    	// 	buff_packet_states->quiet_count++;
    	// }
    	// if (buff_packet_states->quiet_count > 20) {
    	// 	buff_packet_states->quiet_count = 0;
    	// 	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "对方长时间无响应，停止重发，复原");
    	// 	buff_packet_states->active = 0;
    	// 	buff_packet_states->window_left = 0;
    	// }
    }
    printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "发送完成");
	printk(" %s %s %d 总的发送次数%d\n", __time_str__, __func__, __LINE__, buff_packet_states[0].total_send_count);
	// 发送次数最多的帧
	int max = 0;
	for(int i = 1; i < MAX_FRAME_COUNT; i++) {
		if (buff_packet_states[i].total_send_count > max) {
			max = buff_packet_states[i].total_send_count;
		}
	}
	printk(" %s %s %d 最多的发送次数为：%d\n", __time_str__, __func__, __LINE__, max);
	buff_packet_states[0].active = 0;
    return 0;
}


// 接收到ACK帧后，修改状态
void process_ack_frame(const uint8_t* can_frame_data) {
	buff_packet_states->quiet_count = 0;
	int i;
	for(i = 0; i < 8; i++)
	{
		printk("%02x ", can_frame_data[i]);
	}
	printk("\n");
	if (*can_frame_data == 0xff) {
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "接收到ACK");
		uint16_t frame_no = *(uint16_t*)(can_frame_data + 6);
		printk("%s %d 收到ACK，帧号为：%d\n", __func__, __LINE__, frame_no);
		if (buff_packet_states->window_left == frame_no) {
			buff_packet_states->quick_retry_count++;
		}
		if (frame_no != 0xFFFF) {
			buff_packet_states->window_left = frame_no;
			printk("%s %d 收到ACK，窗口左边界更新为：%d\n", __func__, __LINE__, frame_no);
			buff_packet_states->remaining_frames = buff_packet_states->total_frames - frame_no;

		}
		else{
			buff_packet_states->window_left = 0;// 重发
			printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "收到FFFF AXK，重发整个包");
			// pkt_state->data_len = len;
			// buff_packet_states->remaining = buff_packet_states->data_len;
			// pkt_state->total_frames = total_frames;
			buff_packet_states->remaining_frames = buff_packet_states->total_frames ;
			buff_packet_states->retry_count = 0;
			buff_packet_states->acked = 0;
		}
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
