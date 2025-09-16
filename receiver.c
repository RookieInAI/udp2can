#include "udp2can.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
//#include <memory.h>
//No More

// 处理数据帧
void process_data_frame(uint8_t* can_frame_data) {
	can_udp_header_t* header = (can_udp_header_t*) can_frame_data;
	// uint8_t packet_id = header->packet_id;
	uint8_t packet_id = 0;// 无并发版本，包号默认为0；
	uint16_t current_frame = header->current_frame;
	reassembly_buffer_t* buf = buff_reassembly_buffers;

	if (header->current_frame != 0 && !buf->active) {
		// 缓冲区未创建，当前帧不为第一帧，说明第一个帧已经丢了。直接丢弃
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前帧不为0，但接收器未激活，丢弃包，等待首帧");
		return;
	} else if (header->current_frame != 0 && buf->active
			&& header->current_frame > buf->total_frames) {
		// 说明帧数或者总帧数错误，直接丢弃
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__,
				"当前帧不为0，但接收器已激活，当前帧大于当前包最大帧号，丢弃当包，等待首帧");
		return;
	}
	uint8_t* payload = can_frame_data + sizeof(can_udp_header_t); // 纯数据
	if (header->current_frame == 0 && buf->active) {
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "接收到首帧，但接收器已激活，丢弃已读数据，重置接收器");
		memset(buf, 0, sizeof(reassembly_buffer_t));
	}
	// 查找或创建重组缓冲区

	if (!buf->active) { // 刚开始接收，还没有分配缓冲区 // 一定第 0 帧
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "重置接收器，激活接收器");
		memset(buf, 0, sizeof(reassembly_buffer_t));
		buf->active = 1;// 激活缓冲区；

		uint16_t total_frames = *(uint16_t*) payload; // 取两个字节
		uint16_t checksum = *(uint16_t*) (payload + 2);
		buf->packet_id = packet_id;
		buf->total_frames = total_frames;
		buf->checksum = checksum;
		printk("%s %d 当前包总帧数为： %d\n", __func__, __LINE__, total_frames);

		memset(buf->data_buffer, 0,
				(buf->total_frames - 2) * MAX_CAN_PAYLOAD + 2);
		size_t bitmap_size = (total_frames + 7) / 8;
		memset(buf->received_frames_bitmap, 0, bitmap_size);
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "接收器设置完毕");
	}

	if (current_frame != buf->total_frames - 1 && current_frame != 0) {
		// 存储数据 // 第0帧没有数据 // 尾帧也没有数据
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前帧不为首帧、尾帧，拷贝数据到缓冲区");
		size_t offset = (current_frame - 1) * MAX_CAN_PAYLOAD;
		memcpy(buf->data_buffer + offset, payload, MAX_CAN_PAYLOAD); // 第0帧复制0个字节
	} else if (current_frame != 0) {
		// 记录长度
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前帧为尾帧，记录数据长度");
		buf->data_len = *(uint16_t*) (payload);
	}
	// 标记该帧已接收
	uint32_t byte_index = current_frame / 8;
	uint32_t bit_index = current_frame % 8;
	if (!(buf->received_frames_bitmap[byte_index] & (1 << bit_index))) { //
		buf->received_frames_count++;
	}
	buf->received_frames_bitmap[byte_index] |= (1 << bit_index);

	// 更新lacked_frame_min
	int i = current_frame;
	for (i=buf->lacked_frame_min;i<buf->total_frames;i++) {
		byte_index = i / 8;
		bit_index = i % 8;
		if (!(buf->received_frames_bitmap[byte_index] & (1 << bit_index))) {
			buf->lacked_frame_min = i;
			printk("%s %d 当前包缺失帧号 %d\n", __func__, __LINE__, i);
			break;
		}
	}// 这里如果说，最后缺的一帧不是尾帧，会出错。
	if (i == buf->total_frames) {
		buf->lacked_frame_min = buf->total_frames;
	}

	// 检查是否已接收所有帧
	int all_received = buf->received_frames_count == buf->total_frames;

	if (all_received) {
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前包接收完毕");
		size_t data_len = buf->data_len;

		memcpy(buf->data_buffer + data_len, &buf->checksum, 2);

		if (!verify_crc16(buf->data_buffer, data_len + 2)) {
			printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前包校验失败，等待重发");
			send_ack_frame(0xFFFF);
			buf->active = 0;
			memset(buf, 0, sizeof(reassembly_buffer_t));
			return;
		}
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前包校验成功");

		send_ack_frame(buff_reassembly_buffers->lacked_frame_min + 1); // 发送尾帧

		buf->active = 0;
		buf->done = 1;// 标志数据准备完成。
	}
	else{
		printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前包还未接收完毕, 发送最小缺失帧号,已经接收到的帧有：");
		// 输出已经接收到的帧号
		int i;
		for (i = 0; i < buf->total_frames; i++) {
			byte_index = i / 8;
			bit_index = i % 8;
			if (buf->received_frames_bitmap[byte_index] & (1 << bit_index)) {
				printk("%d ", i);
			}
		}
		printk("\n");
		// 打印buf->received_frames_count 和 buf->total_frames;
		printk("%s %d 已接收帧数 %d, 总帧数 %d\n", __func__, __LINE__, buf->received_frames_count, buf->total_frames);
		send_ack_frame(buff_reassembly_buffers->lacked_frame_min);
	}
}

void send_ack_frame(uint16_t frame_no) {
	T_CAN_DFRAME frame;
	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "发送ACK");
	// 设置CAN帧ID
	frame.format = 1;
	frame.id = 1;
	frame.length = 8;// 总是使用8字节数据长度

	memset(frame.data, 0xFF, 6);
	memcpy(frame.data+6, &frame_no, 2);
	int i;
	for(i = 0; i < 8; i++)
	{
		printk("%02x ", frame.data[i]);
	}
	printk("\n");

	kbspRawCanSend(0, &frame);
	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "发送ACK，完毕");
}

void send_data_buffer(uint8_t* data, uint16_t data_len) {
	T_CAN_DFRAME frame;
	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "发送当前包内容");
	printk("%s %d 当前包长度 %d\n", __func__, __LINE__, data_len);
	// 设置CAN帧ID
	frame.format = 1;
	frame.id = 1;
	frame.length = 8;// 总是使用8字节数据长度

	while (data_len >= 8) {
		memcpy(frame.data, data, 8);
		data += 8;
		kbspRawCanSend(0, &frame);
	}
	if (data_len != 0) {
		memset(frame.data, 0, 8);
		memcpy(frame.data, data, data_len);
		frame.length = data_len;
		kbspRawCanSend(0, &frame);
	}
	printk(" %s %s %d %s\n", __time_str__, __func__, __LINE__, "当前包发送完成");
}

// 清理超时的重组缓冲区
//void cleanup_timed_out_buffers(reassembly_buffer_t** reassembly_buffers) {
//    struct timeval now;
//    gettimeofday(&now, NULL);
//
//    int i = 0; // 无并发，仅1个包；
//    // for (i = 0; i < 1; i++) {
//    reassembly_buffer_t* buf = reassembly_buffers[i];
//    if (buf) {
//        // 计算时间差(毫秒)
//        long elapsed_ms = (now.tv_sec - buf->last_receive_time.tv_sec) * 1000 +
//                         (now.tv_usec - buf->last_receive_time.tv_usec) / 1000;
//
//        if (elapsed_ms > ACK_TIMEOUT_MS * 2) {
//            // 清理超时的重组缓冲区
//            //printk("Cleaning up timed out reassembly buffer for packet %d\n", buf->packet_id);
//            free(buf->received_frames_bitmap);
//            free(buf->data_buffer);
//            free(buf);
//            reassembly_buffers[i] = NULL;
//        }
//    }
//    // }
//}


