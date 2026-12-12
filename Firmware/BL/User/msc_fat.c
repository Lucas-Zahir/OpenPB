#include "msc_fat.h"

#ifdef ADD_DEFAULT_FILE
#define TXT_FILE "test file"
#endif

#ifdef CFG_EXAMPLE_MSC_READONLY
const
#endif
uint8_t msc_disk[FAT_INFO_SECTOR_NUM][DISK_BLOCK_SIZE] = {0};

//FAT的引导区参数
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
	{(FAT_TABLE_NUM&0xFF),((FAT_TABLE_NUM>>8)&0xFF)},		//一个FAT表占用3个扇区，256KB一个放不下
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

//卷标条目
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

/* 零字节的System Volume Information文件 */
static const FAT_BaseEntry_t fat_system_volume_file = {
    .Name = {
        'S', 'Y', 'S', 'T', 'E', 'M', '~', '1',
        ' ', ' ', ' '
    },
    .Attribute      = 0x07,
    .Reserved       = 0x00,
    .CreationMS     = 0x00,
    .CreationTime   = {0x00, 0x00},
    .CreationDate   = {0x00, 0x00},
    .LastAccessDate = {0x00, 0x00},
    .FirstClusterHI = {0x00, 0x00},
    .LastWriteTime  = {0x00, 0x00},
    .LastWriteDate  = {0x00, 0x00},
    .FirstClusterLO = {0x00, 0x00},
    .Size           = {0x00, 0x00, 0x00, 0x00}
};

//"Information" + UTF-16 结束符
static const uint8_t fat_system_volume_lfn2[32] = {
    0x42, 0x20, 0x00, 0x49, 0x00, 0x6E, 0x00, 0x66,
    0x00, 0x6F, 0x00, 0x0F, 0x00, 0x72, 0x72, 0x00,
    0x6D, 0x00, 0x61, 0x00, 0x74, 0x00, 0x69, 0x00,
    0x6F, 0x00, 0x00, 0x00, 0x6E, 0x00, 0x00, 0x00
};

//"System Volume"
static const uint8_t fat_system_volume_lfn1[32] = {
    0x01, 0x53, 0x00, 0x79, 0x00, 0x73, 0x00, 0x74,
    0x00, 0x65, 0x00, 0x0F, 0x00, 0x72, 0x6D, 0x00,
    0x20, 0x00, 0x56, 0x00, 0x6F, 0x00, 0x6C, 0x00,
    0x75, 0x00, 0x00, 0x00, 0x6D, 0x00, 0x65, 0x00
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

void fat_info_init(void)
{
	//初始化引导区参数
	memcpy(msc_disk,&fat_bootsector,sizeof(fat_bootsector));
	
	//设置魔数
	msc_disk[0][DISK_BLOCK_SIZE-1] = 0xAA;
	msc_disk[0][DISK_BLOCK_SIZE-2] = 0x55;
	
	//设置FAT表初始化
	msc_disk[1][0] = 0xF8;
	msc_disk[1][1] = 0xFF;
	msc_disk[1][2] = 0xFF;
	
	//初始化根目录
	memcpy(&msc_disk[FAT_TABLE_NUM+1][0],\
			&fat_volumelabel,sizeof(fat_volumelabel));

	//手动生成一个System Volume Information，
	//阻止系统生成System Volume Information
	memcpy(&msc_disk[FAT_TABLE_NUM+1][32],fat_system_volume_lfn2,
			sizeof(fat_system_volume_lfn2));
	memcpy(&msc_disk[FAT_TABLE_NUM+1][64],fat_system_volume_lfn1,
			sizeof(fat_system_volume_lfn1));
	memcpy(&msc_disk[FAT_TABLE_NUM+1][96],&fat_system_volume_file,
			sizeof(fat_system_volume_file));
	
#ifdef ADD_DEFAULT_FILE

	//添加默认文件
	memcpy(&msc_disk[FAT_TABLE_NUM+1][128],\
			&fat_defaultfile,sizeof(fat_defaultfile));
	
	//修改对应的FAT表
	msc_disk[1][1] = 0xFF;
	msc_disk[1][2] = 0xFF;
	msc_disk[1][3] = 0xFF;
	msc_disk[1][4] = 0x0F;
	
	//填充文件内容
	memcpy(&msc_disk[FAT_TABLE_NUM+2][0],TXT_FILE,sizeof(TXT_FILE));
	
#endif

}

void fat_init(void)
{
	uint32_t i;
	volatile uint8_t init_flag = 1;
	
	
	init_flag = memcmp((uint8_t *)FAT_INFO_BASE,&fat_bootsector,sizeof(fat_bootsector));
	
	/* FAT信息不对，需要擦除并修改 */
	if(init_flag != 0){
		
		fat_info_init();
		
		SYS_UnlockReg();
		FMC_Open();
		FMC_ENABLE_AP_UPDATE();
		
		//擦除整个APROM，
		for(i=0;i<((FMC_APROM_END-FAT_INFO_BASE)/FMC_FLASH_PAGE_SIZE);i++){
			FMC_Erase(APP_BASE_ADDR+(FMC_FLASH_PAGE_SIZE*i));
		}
		
		for(i=0;i<((FAT_INFO_SECTOR_NUM*DISK_BLOCK_SIZE)/4);i++){
			FMC_Write((FAT_INFO_BASE+(4*i)),*(((uint32_t *)msc_disk)+i));
		}
		
		FMC_DISABLE_AP_UPDATE();
		FMC_Close();
		SYS_LockReg();
	}

}
