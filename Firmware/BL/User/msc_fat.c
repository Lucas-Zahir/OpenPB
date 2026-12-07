#include "msc_fat.h"

#ifdef ADD_DEFAULT_FILE
#define TXT_FILE "test file"
#endif

#ifdef CFG_EXAMPLE_MSC_READONLY
const
#endif
uint8_t msc_disk[LDROM_BLOCK_NUM][LDROM_BLOCK_SIZE] = {0};

FAT_BootSector_t fat_bootsector = {
	{0xEB,0x3C,0x90},										//跳转指令
	"MSDOS5.0",												//OEM名称
	{(DISK_BLOCK_SIZE&0xFF),((DISK_BLOCK_SIZE>>8)&0xFF)},	//每个扇区512字节
	0x01,													//每个簇1个扇区
	{0x01,0x00},											//保留扇区数为1
	0x01,													//FAT表数量为1
	{0x10,0x00},											//根目录下最大存放16个文件
	{(DISK_BLOCK_NUM&0xFF),((DISK_BLOCK_NUM>>8)&0xFF),},	//总扇区数为512
	0xF8,													//介质描述符
	{(DISK_SECTOR_NUM&0xFF),((DISK_SECTOR_NUM>>8)&0xFF)},	//一个FAT表占用3个扇区，256KB一个放不下
	{0x01,0x00},											//每磁道1个扇区数
	{0x01,0x00},											//磁头数
	{0x00,0x00,0x00,0x00},									//隐藏扇区数
	{0x00,0x00,0x00,0x00},									//总扇区数
	0x80,													//驱动器号
	0x00,													//保留字节
	0x29,													//扩展引导签名
	{0x34,0x12,0x00,0x00},									//卷序列号
	"OpenPB MSC ",											//U盘的名字
	"FAT12   "												//文件系统类型
};

FAT_BaseEntry_t fat_volumelabel = {
	"OpenPB MSC ",
	0x08,
	0x00,
	0x00,
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00},
	{0x00,0x00,0x00,0x00}
};

#ifdef ADD_DEFAULT_FILE
FAT_BaseEntry_t fat_defaultfile = {
	"TEST    TXT",
	0x20,
	0x00,
	0xC6,
	{0x52,0x6D},
	{0x65,0x43},
	{0x65,0x43},
	{0x00,0x00},
	{0x88,0x6D},
	{0x65,0x43},
	{0x02,0x00},
	{sizeof(TXT_FILE)-1,0x00,0x00,0x00}
};
#endif

void fat_init(void)
{
	//初始化引导区参数
	memcpy(msc_disk,&fat_bootsector,sizeof(fat_bootsector));
	
	//设置魔数
	msc_disk[0][DISK_BLOCK_SIZE-1] = 0xAA;
	msc_disk[0][DISK_BLOCK_SIZE-2] = 0x55;
	
	//设置FAT表初始化
	msc_disk[1][0] = 0xF8;
	msc_disk[1][1] = 0x0F;
	
	//初始化根目录
	memcpy(&msc_disk[DISK_SECTOR_NUM+1][0],\
			&fat_volumelabel,sizeof(fat_volumelabel));

#ifdef ADD_DEFAULT_FILE

	//添加默认文件
	memcpy(&msc_disk[DISK_SECTOR_NUM+1][sizeof(fat_volumelabel)],\
			&fat_defaultfile,sizeof(fat_defaultfile));
	
	//修改对应的FAT表
	msc_disk[1][1] = 0xFF;
	msc_disk[1][2] = 0xFF;
	msc_disk[1][3] = 0xFF;
	msc_disk[1][4] = 0x0F;
	
	//填充文件内容
	memcpy(&msc_disk[DISK_SECTOR_NUM+2][0],TXT_FILE,sizeof(TXT_FILE));
	
#endif

}

void ldrom_init(void)
{
	uint32_t i;
	volatile uint8_t init_flag = 0;
	
	/* 校验LDROM中的FAT信息是否正确，以判断是否被擦除 */
	for(i=0;i<DISK_BLOCK_SIZE;i++){
		if(*((uint8_t *)FMC_LDROM_BASE+i) != msc_disk[0][i]){
			init_flag = 1;
		}
	}
	
	/* 说明LDROM中的FAT信息不对，需要擦除并修改 */
	if(init_flag != 0){
		SYS_UnlockReg();
		FMC_Open();
		
		FMC_ENABLE_LD_UPDATE();
		FMC_Erase(FMC_LDROM_BASE);
		FMC_Erase(FMC_LDROM_BASE+FMC_FLASH_PAGE_SIZE);
		
		for(i=0;i<((FMC_LDROM_END-FMC_LDROM_BASE)/4);i++){
			FMC_Write((FMC_LDROM_BASE+(4*i)),*(((uint32_t *)msc_disk)+i));
		}
		
		FMC_Close();
		SYS_LockReg();
	}

}
