#ifndef __MSC_FAT_H_
#define __MSC_FAT_H_

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "NuMicro.h"
#include "bootloader_config.h"

#define DISK_BLOCK_NUM			512
#define DISK_BLOCK_SIZE 		512

#define FAT_BOOT_SIZE			1
#define	FAT_TABLE_NUM			(((((DISK_BLOCK_NUM)+2)*12+7)/8+DISK_BLOCK_SIZE-1)/DISK_BLOCK_SIZE)
#define FAT_ROOT_DIR_SIZE		1
#define FAT_INFO_SECTOR_NUM		(FAT_BOOT_SIZE+FAT_TABLE_NUM+FAT_ROOT_DIR_SIZE)

#define FAT_SEC_PER_FLSH_SEC	(FMC_FLASH_PAGE_SIZE/DISK_BLOCK_SIZE)

#define FAT_INFO_BASE			APP_BASE_ADDR
#define FAT_DATA_BASE			(APP_BASE_ADDR+(FAT_INFO_SECTOR_NUM*DISK_BLOCK_SIZE))

//#define ADD_DEFAULT_FILE

/***************** FAT引导区参数 *****************/
typedef struct 
{
	uint8_t jmpBoot[3];			//跳转指令
	uint8_t OEMName[8];			//OEM名称
	uint8_t BytsPerSec[2];		//每个扇区的字节数
	uint8_t SecPerClus;			//每个簇的扇区数
	uint8_t ResvdSecCnt[2];		//保留扇区数
	uint8_t NumFATs;			//FAT表数量
	uint8_t RootEntCnt[2];		//根目录数(根目录下的最大文件数)
	uint8_t TotSec16[2];		//总扇区数
	uint8_t Media;				//介质描述符
	uint8_t FATSz16[2];			//每个FAT表占用的扇区
	uint8_t SecPerTrk[2];		//每磁道扇区数
	uint8_t NumHeads[2];		//磁头数
	uint8_t HiddSec[4];			//隐藏扇区数
	/***************** 扩展参数与卷信息 *****************/
	uint8_t TotSec32[4];		//总扇区数
	uint8_t DrvNum;				//驱动器号
	uint8_t Reserved1;			//保留字节
	uint8_t BootSig;			//扩展引导签名
	uint8_t VolID[4];			//卷序列号
	uint8_t VolLab[11];			//U盘的名字
	uint8_t FilSysType[8];		//文件系统类型
}FAT_BootSector_t;

/***************** FAT文件系统基础条目 *****************/
typedef struct
{
	uint8_t Name[11];				//名称
	uint8_t Attribute;				//文件属性
	uint8_t Reserved;				//保留位
	uint8_t CreationMS;				//创建时间，100ms
	uint8_t CreationTime[2];		//创建时间
	uint8_t CreationDate[2];		//创建日期
	uint8_t LastAccessDate[2];		//最后访问日期
	uint8_t FirstClusterHI[2];		//起始簇号高位
	uint8_t LastWriteTime[2];		//最后修改时间
	uint8_t LastWriteDate[2];		//最后修改日期
	uint8_t FirstClusterLO[2];		//起始簇号低位
	uint8_t Size[4];				//文件大小
}FAT_BaseEntry_t;

extern uint8_t msc_disk[FAT_INFO_SECTOR_NUM][DISK_BLOCK_SIZE];

void fat_init(void);
void ldrom_init(void);

#endif /* __MSC_FAT_H_ */
