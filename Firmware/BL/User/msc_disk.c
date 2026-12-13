/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Ha Thach (tinyusb.org)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#include "board_api.h"
#include "tusb.h"
#include "msc_fat.h"
#include "bootloader_config.h"

#define RETRY_MAX_COUNT		3U

#if CFG_TUD_MSC

// whether host does safe-eject
static bool ejected = false;

// Some MCU doesn't have enough 8KB SRAM to store the whole disk
// We will use Flash as read-only disk with board that has
// CFG_EXAMPLE_MSC_READONLY defined

// Invoked when received SCSI_CMD_INQUIRY, v2 with full inquiry response
// Some inquiry_resp's fields are already filled with default values, application can update them
// Return length of inquiry response, typically sizeof(scsi_inquiry_resp_t) (36 bytes), can be longer if included vendor data.
uint32_t tud_msc_inquiry2_cb(uint8_t lun, scsi_inquiry_resp_t *inquiry_resp, uint32_t bufsize) {
  (void) lun;
  (void) bufsize;
  const char vid[] = "OpenPB";
  const char pid[] = "Mass Storage";
  const char rev[] = "1.0";

  (void) strncpy((char*) inquiry_resp->vendor_id, vid, 8);
  (void) strncpy((char*) inquiry_resp->product_id, pid, 16);
  (void) strncpy((char*) inquiry_resp->product_rev, rev, 4);

  return sizeof(scsi_inquiry_resp_t); // 36 bytes
}

// Invoked when received Test Unit Ready command.
// return true allowing host to read/write this LUN e.g SD card inserted
bool tud_msc_test_unit_ready_cb(uint8_t lun) {
  (void) lun;

  // RAM disk is ready until ejected
  if (ejected) {
    // Additional Sense 3A-00 is NOT_FOUND
    return tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3a, 0x00);
  }

  return true;
}

// Invoked when received SCSI_CMD_READ_CAPACITY_10 and SCSI_CMD_READ_FORMAT_CAPACITY to determine the disk size
// Application update block count and block size
void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size) {
  (void) lun;
	//设置上报给PC的大小，当前是256KB
  *block_count = DISK_BLOCK_NUM;
  *block_size = DISK_BLOCK_SIZE;
}

// Invoked when received Start Stop Unit command
// - Start = 0 : stopped power mode, if load_eject = 1 : unload disk storage
// - Start = 1 : active mode, if load_eject = 1 : load disk storage
bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start, bool load_eject) {
  (void) lun;
  (void) power_condition;

  if (load_eject) {
    if (start) {
      // load disk storage
    } else {
      // unload disk storage
      ejected = true;
    }
  }

  return true;
}

// Callback invoked when received READ10 command.
// Copy disk's data to buffer (up to bufsize) and return number of copied bytes.
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
	(void) lun;

	//读取的扇区大于等于扇区数，最后一个扇区的编号为最大编号max-1
	if (lba >= DISK_BLOCK_NUM) {
		return -1;
	}

	//检查是否超出边界
	if (lba * DISK_BLOCK_SIZE + offset + bufsize > DISK_BLOCK_NUM * DISK_BLOCK_SIZE) {
		return -1;
	}

	uint8_t const *addr = (uint8_t *)(APP_BASE_ADDR+(lba*DISK_BLOCK_SIZE)+offset);

	(void) memcpy(buffer,addr,bufsize);
	
	return (int32_t) bufsize;
}

bool tud_msc_is_writable_cb(uint8_t lun) {
	(void) lun;

	#ifdef CFG_EXAMPLE_MSC_READONLY
	return false;
	#else
	return true;
	#endif
}

//int32_t tud_msc_write10_cb(uint8_t lun,
//                         uint32_t lba,
//                         uint32_t offset,
//                         uint8_t *buffer,
//                         uint32_t bufsize)
//{
//    (void)lun;

//    /* 使用 64 位计算，避免范围检查时加法溢出 */
//    uint64_t disk_offset =
//        (uint64_t)lba * DISK_BLOCK_SIZE + offset;


//    /* 静态缓存，不占用函数栈 */
//    static uint8_t write_buffer[FMC_FLASH_PAGE_SIZE];

//    uint32_t write_addr =
//        FAT_INFO_BASE + (uint32_t)disk_offset;

//    uint32_t remaining = bufsize;
//    int32_t result = -1;

//    SYS_UnlockReg();
//    FMC_Open();
//    FMC_ENABLE_AP_UPDATE();

//    while (remaining > 0)
//    {
//        /* 当前写入地址所在的Flash页 */
//        uint32_t page_base =
//            write_addr & FMC_PAGE_ADDR_MASK;

//        /* 写入起点在当前页内的偏移 */
//        uint32_t page_offset =
//            write_addr - page_base;

//        /* 当前页还能容纳的字节数 */
//        uint32_t chunk =
//            FMC_FLASH_PAGE_SIZE - page_offset;

//        uint32_t retries;

//        /* 本轮只处理当前页能容纳的数据 */
//        if (chunk > remaining)
//        {
//            chunk = remaining;
//        }

//        /* 备份整页，保留本次写入范围以外的数据 */
//        memcpy(write_buffer,
//               (const uint8_t *)page_base,
//               FMC_FLASH_PAGE_SIZE);

//        /* 将本轮输入数据覆盖到页缓存 */
//        memcpy(write_buffer + page_offset,
//               buffer,
//               chunk);

//        /* 擦除当前页，失败时有限重试 */
//        for (retries = RETRY_MAX_COUNT;
//             retries > 0;
//             retries--)
//        {
//            if (FMC_Erase(page_base) == 0)
//            {
//                break;
//            }
//        }

//        if (retries == 0)
//        {
//            goto cleanup;
//        }

//        /* 将整页缓存按 32 位写回 Flash */
//        for (uint32_t pos = 0;
//             pos < FMC_FLASH_PAGE_SIZE;
//             pos += sizeof(uint32_t))
//        {
//            uint32_t word;

//            /* 避免直接强转 uint8_t 数组指针读取 */
//            memcpy(&word,
//                   write_buffer + pos,
//                   sizeof(word));

//            for (retries = RETRY_MAX_COUNT;
//                 retries > 0;
//                 retries--)
//            {
//                if (FMC_Write(page_base + pos, word) == 0)
//                {
//                    break;
//                }
//            }

//            if (retries == 0)
//            {
//                goto cleanup;
//            }
//        }

//        /* 推进 Flash 地址、输入数据位置和剩余长度 */
//        write_addr += chunk;
//        buffer     += chunk;
//        remaining  -= chunk;
//    }

//    /* 所有数据写入完成 */
//    result = (int32_t)bufsize;

//cleanup:
//    FMC_DISABLE_AP_UPDATE();
//    FMC_Close();
//    SYS_LockReg();

//    return result;
//}

// Callback invoked when received WRITE10 command.
// Process data in buffer to disk's storage and return number of written bytes
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) 
{
	(void) lun;
	
	// out of ramdisk
	if(lba >= DISK_BLOCK_NUM) {
		return -1;
	}
	
	//检查是否超出边界
	if(((lba*DISK_BLOCK_SIZE)+offset+bufsize)>(DISK_BLOCK_NUM*DISK_BLOCK_SIZE)){
		return -1;
	}
	
#ifdef CFG_EXAMPLE_MSC_READONLY
	(void) lba;
	(void) offset;
	(void) buffer;
	
	return -1
#else
	
	static uint8_t wirte_buffer[FMC_FLASH_PAGE_SIZE];				//写入数据的缓冲区
	uint32_t write_addr = FAT_INFO_BASE+lba*DISK_BLOCK_SIZE+offset;	//计算在FLASH中的偏移地址
	uint32_t remaining = bufsize;									//剩余的字节数
	int32_t result = -1;											//返回值
	
	//解除对APROM写入保护
	SYS_UnlockReg();
	FMC_Open();
	FMC_ENABLE_AP_UPDATE();
	
	//还有余下未写入的数据时继续写入数据
	while(remaining>0){
		
		//获取写入地址的扇区起始地址
		uint32_t page_base = write_addr & FMC_PAGE_ADDR_MASK;
		
		//计算在扇区中的偏移地址
		uint32_t page_offset = write_addr - page_base;
		
		//当前页还能容纳的字节数
        uint32_t chunk = FMC_FLASH_PAGE_SIZE - page_offset;
		
		//重试次数
		uint32_t retries;
		
		if(chunk > remaining){
			chunk = remaining;
		}
		
		//将扇区中的数据先读取出来
		memcpy(wirte_buffer,(uint8_t *)page_base,FMC_FLASH_PAGE_SIZE);
		
		//将本轮输入的数据覆盖到扇区缓存中
		memcpy(wirte_buffer+page_offset,buffer,chunk);
		
		//擦除当前扇区
		for(retries=RETRY_MAX_COUNT;retries>0;retries--){
			if(FMC_Erase(page_base) == 0)
				break;
		}
		
		//擦除扇区异常
		if(retries == 0)
			goto cleanup;
		
		//回写数据
		for(uint32_t i =0;i<(FMC_FLASH_PAGE_SIZE)/4;i++){
			for(retries=RETRY_MAX_COUNT;retries>0;retries--){
				if(FMC_Write((page_base+(4*i)),*(((uint32_t *)wirte_buffer)+i)) == 0)
					break;
			}
			//写入数据异常
			if(retries == 0)
				goto cleanup;
		}
		
        write_addr += chunk;
        buffer     += chunk;
        remaining  -= chunk;
		
	}
	
	result = bufsize;
	
cleanup:
	FMC_DISABLE_AP_UPDATE();
	FMC_Close();
	SYS_LockReg();
	
	return result;
	
#endif /* CFG_EXAMPLE_MSC_READONLY */

}

// Callback invoked when received an SCSI command not in built-in list below
// - READ_CAPACITY10, READ_FORMAT_CAPACITY, INQUIRY, MODE_SENSE6, REQUEST_SENSE
// - READ10 and WRITE10 has their own callbacks
int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void *buffer, uint16_t bufsize) {
  (void) lun;
  (void) scsi_cmd;
  (void) buffer;
  (void) bufsize;

  // currently no other commands are supported

  // Set Sense = Invalid Command Operation
  (void) tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);

  return -1; // stall/failed command request;
}

#endif
