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

// Callback invoked when received WRITE10 command.
// Process data in buffer to disk's storage and return number of written bytes
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) 
{
	(void) lun;
	static uint8_t wirte_buffer[FMC_FLASH_PAGE_SIZE];	//写入数据的缓冲区
	uint32_t tar_section_base;							//计算目标扇区的起始地址
	uint16_t i,j,z;
	
	
	// out of ramdisk
	if(lba >= DISK_BLOCK_NUM) {
		return -1;
	}
	
		//检查是否超出边界
	if(((lba*DISK_BLOCK_SIZE)+offset+bufsize)>(DISK_BLOCK_NUM*DISK_BLOCK_SIZE)){
		return -1;
	}
	
#ifndef CFG_EXAMPLE_MSC_READONLY
	
	//解除对APROM写入保护
	SYS_UnlockReg();
	FMC_Open();
	FMC_ENABLE_AP_UPDATE();
	
	if(((lba%FAT_SEC_PER_FLSH_SEC)*DISK_BLOCK_SIZE+offset+bufsize) > FMC_FLASH_PAGE_SIZE){	//需要跨写扇区
		
		//获取目标写入地址所处扇区的起始地址
		tar_section_base = (FAT_INFO_BASE+(lba*DISK_BLOCK_SIZE)+offset)&FMC_PAGE_ADDR_MASK;
		
		//获取写入地址所处扇区的数据
		memcpy(wirte_buffer,(uint8_t *)tar_section_base,FMC_FLASH_PAGE_SIZE);
		
		//修改写入缓冲区中的数据
		for(i=((lba%FAT_SEC_PER_FLSH_SEC)*DISK_BLOCK_SIZE+offset),j=0;i<FMC_FLASH_PAGE_SIZE;i++,j++){
			wirte_buffer[i] = buffer[j];
		}
		
		//擦除目标扇区
		z = RETRY_MAX_COUNT;
		
		do{
			if(FMC_Erase(tar_section_base))
				z--;
			else
				break;
		}while(z);
		
		if(z == 0)
			goto err;
		
		
		//将数据写入到FLASH中
		for(i=0;i<(FMC_FLASH_PAGE_SIZE)/4;i++){
			
			z = RETRY_MAX_COUNT;
			
			do{
				if(FMC_Write((tar_section_base+(4*i)),*(((uint32_t *)wirte_buffer)+i)))
					z--;
				else
					break;
			}while(z);
			
			if(z == 0)
				goto err;
			
		}
		
		//获取下一个扇区的起始地址
		tar_section_base += FMC_FLASH_PAGE_SIZE;
		
		//获取下一个扇区的数据
		memcpy(wirte_buffer,(uint8_t *)tar_section_base,FMC_FLASH_PAGE_SIZE);
		
		//修改写入缓冲区中的数据,处理上次跨写扇区数据中剩下的数据
		for(i = 0; i<(bufsize-j);i++){
			wirte_buffer[i] = buffer[j+i];
		}
		
		//擦除目标扇区
		z = RETRY_MAX_COUNT;
		
		do{
			if(FMC_Erase(tar_section_base))
				z--;
			else
				break;
		}while(z);
		
		if(z == 0)
			goto err;
		
		//将数据写入到FLASH中
		for(i=0;i<(FMC_FLASH_PAGE_SIZE)/4;i++){
			z = RETRY_MAX_COUNT;
			
			do{
				if(FMC_Write((tar_section_base+(4*i)),*(((uint32_t *)wirte_buffer)+i)))
					z--;
				else
					break;
			}while(z);

			if(z == 0)
				goto err;
			
		}
		
	}else{	//写操作都在一个扇区内
		
		//获取目标写入地址所处扇区的起始地址
		tar_section_base = (FAT_INFO_BASE+(lba*DISK_BLOCK_SIZE)+offset)&FMC_PAGE_ADDR_MASK;
		
		//获取写入地址所处扇区的数据
		memcpy(wirte_buffer,(uint8_t *)tar_section_base,FMC_FLASH_PAGE_SIZE);
		
		//修改写入缓冲区中的数据
		for(i=((lba%FAT_SEC_PER_FLSH_SEC)*DISK_BLOCK_SIZE+offset),j=0;
			i<((lba%FAT_SEC_PER_FLSH_SEC)*DISK_BLOCK_SIZE+offset+bufsize);i++,j++){
			wirte_buffer[i] = buffer[j];
		}
		
		//擦除目标扇区
		z = RETRY_MAX_COUNT;
		
		do{
			if(FMC_Erase(tar_section_base))
				z--;
			else
				break;
		}while(z);
		
		if(z == 0)
			goto err;
		
		//将数据写入到FLASH中
		for(i=0;i<(FMC_FLASH_PAGE_SIZE)/4;i++){
			
			z = RETRY_MAX_COUNT;
			
			do{
				if(FMC_Write((tar_section_base+(4*i)),*(((uint32_t *)wirte_buffer)+i)))
					z--;
				else
					break;
			}while(z);

			if(z == 0)
				goto err;
		}
		
	}
	
	//使能对APROM写入保护
	FMC_DISABLE_AP_UPDATE();
	FMC_Close();
	SYS_LockReg();
	
#else
	
	(void) lba;
	(void) offset;
	(void) buffer;
	
#endif /* CFG_EXAMPLE_MSC_READONLY */

	return (int32_t) bufsize;
	
err:
	//使能对APROM写入保护
	FMC_DISABLE_AP_UPDATE();
	FMC_Close();
	SYS_LockReg();
	return -1;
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
