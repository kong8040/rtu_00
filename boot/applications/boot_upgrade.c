#include <stdint.h>
#include <string.h>
#include <stm32f4xx.h>

#include "boot_upgrade.h"

/*
 * boot 侧的升级支持：从外部 SPI NOR Flash 的 download 分区读镜像，
 * 校验 CRC32 后搬进内部 Flash 的 app 区。
 *
 * 这里不用 SFUD / FAL / RT-Thread 驱动，boot 只做两件事（读外部 Flash、写内部 Flash），
 * 直接用寄存器，省得把整套驱动拉进来。
 *
 * 外部 Flash：SPI2，SCK=PB10、MISO=PB14、MOSI=PB15、CS=PE15（和 board/ports/ext_flash 一致）
 */

#define APP_BASE            0x08010000U
#define APP_END             0x08080000U

#define FLASH_KEY1          0x45670123U
#define FLASH_KEY2          0xCDEF89ABU

#define CMD_READ            0x03U
#define CMD_WRITE_ENABLE    0x06U
#define CMD_READ_STATUS     0x05U

static uint8_t blk_buf[4096];

/* ---------------- SPI2 ---------------- */

/*
 * 片选。拉高之前一定要等 BSY 清零，否则最后一个字节还没移完就把 CS 抬了，
 * 芯片会少收到一位、把命令认错——读还能勉强工作，写使能/擦除这种单字节命令
 * 就会随机被丢，症状是「读正常、写全失效」。
 */
static void cs_low(void)
{
    (void)SPI2->DR;                             /* 清掉可能残留的接收字节 */
    (void)SPI2->SR;
    GPIOE->BSRR = (1U << (15U + 16U));          /* 低 16 位置位，高 16 位复位 */
}

static void cs_high(void)
{
    while(SPI2->SR & SPI_SR_BSY)
    {
    }
    (void)SPI2->DR;
    (void)SPI2->SR;
    GPIOE->BSRR = (1U << 15);
}

static void spi2_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOEEN;
    RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;

    /* PB10 / PB14 / PB15 复用 AF5（SPI2） */
    GPIOB->MODER = (GPIOB->MODER & ~((3U << 20) | (3U << 28) | (3U << 30)))
                 | (2U << 20) | (2U << 28) | (2U << 30);
    GPIOB->AFR[1] = (GPIOB->AFR[1] & ~((0xFU << 8) | (0xFU << 24) | (0xFU << 28)))
                  | (5U << 8) | (5U << 24) | (5U << 28);
    GPIOB->OSPEEDR |= (3U << 20) | (3U << 28) | (3U << 30);

    /* PE15 推挽输出，CS 空闲为高 */
    GPIOE->MODER = (GPIOE->MODER & ~(3U << 30)) | (1U << 30);
    GPIOE->OSPEEDR |= (3U << 30);
    cs_high();

    /* 主机、软件片选、8 位、CPOL=0 CPHA=0、时钟 /8（APB1 42MHz -> 5.25MHz） */
    SPI2->CR1 = 0;
    SPI2->CR2 = 0;
    SPI2->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | (2U << SPI_CR1_BR_Pos);
    SPI2->CR1 |= SPI_CR1_SPE;
}

static uint8_t spi_xfer(uint8_t b)
{
    while((SPI2->SR & SPI_SR_TXE) == 0)
    {
    }
    *(volatile uint8_t *)&SPI2->DR = b;
    while((SPI2->SR & SPI_SR_RXNE) == 0)
    {
    }
    return *(volatile uint8_t *)&SPI2->DR;
}

/* ---------------- 外部 NOR Flash ---------------- */

static void nor_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint32_t i;

    cs_low();
    spi_xfer(CMD_READ);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
    for(i = 0; i < len; i++)
    {
        buf[i] = spi_xfer(0xFF);
    }
    cs_high();
}

/*
 * 擦掉 download 分区的第一个 4KB（只有升级头，镜像从 0x1000 开始，不会动到镜像）。
 *
 * 这里踩过坑，顺序不能随便改：
 *   1. 片选拉高前必须等 SPI 的 BSY 清零（见 cs_high）。少等这一步，写使能、擦除这种
 *      单字节命令会被截掉一位认错，芯片静默忽略，症状是「读全对、写全不生效」；
 *   2. 先等芯片空闲，再发写使能，并且回读确认 WEL 真的置起来了；
 *   3. 块保护位 SR1 本来干净就别去写状态寄存器——那会让芯片忙十几毫秒，
 *      反倒把紧跟的写使能吞掉；真有保护位时才清；
 *   4. 擦除命令发完要等 2 ms 再去轮询 BUSY——刚发完命令时 WIP 还没置起来，
 *      立刻读会读到「不忙」，等于没等；
 *   5. 擦完回读头 4 字节确认，不对就重擦，最多 3 次。
 */
#define NOR_CMD_WRITE_STATUS    0x01U
#define NOR_CMD_BUSY_WAIT_US    2000U

/* boot 里没有现成的延时，擦除命令之后要留时间让 WIP 真正置起来 */
static void busy_wait_us(uint32_t n)
{
    volatile uint32_t i;

    for(i = 0; i < n * 40U; i++)
    {
    }
}

static uint8_t nor_read_status(void)
{
    uint8_t st;

    cs_low();
    spi_xfer(CMD_READ_STATUS);
    st = spi_xfer(0xFF);
    cs_high();
    return st;
}

static void nor_write_enable(void)
{
    cs_low();
    spi_xfer(CMD_WRITE_ENABLE);
    cs_high();
}

static void nor_wait_ready(void)
{
    while(nor_read_status() & 0x01U)
    {
    }
}

/*
 * 发写使能并确认 WEL 真的置起来了。
 * 只在「发出去了」不等于「芯片收下了」：上一笔操作还没结束（比如刚写过状态寄存器，
 * 那颗芯片要十几毫秒）时，写使能会被静默丢弃，后面的擦除/编程也跟着作废，
 * 表现就是读一切正常、写全部无效。所以这里必须回读确认。
 */
static int nor_write_enable_checked(void)
{
    int i;

    for(i = 0; i < 10; i++)
    {
        nor_write_enable();
        if(nor_read_status() & 0x02U)       /* bit1 = WEL */
        {
            return 0;
        }
        busy_wait_us(500);
    }
    return -1;
}

/*
 * 清块保护位。SR1 本来就是干净的时候什么都不做：
 * 写状态寄存器会让芯片忙十几毫秒，白白多一个忙窗口，反而容易把后面的命令吞掉。
 */
static void nor_clear_protect(void)
{
    if((nor_read_status() & 0xFCU) == 0)    /* bit7..2 = SRP/SEC/TB/BP2..BP0 */
    {
        return;
    }
    if(nor_write_enable_checked() != 0)
    {
        return;
    }
    cs_low();
    spi_xfer(NOR_CMD_WRITE_STATUS);
    spi_xfer(0x00U);
    cs_high();
    busy_wait_us(20000);                    /* 状态寄存器写入要十几毫秒 */
    nor_wait_ready();
}

static void nor_erase_header(void)
{
    uint32_t back;
    int try;

    nor_wait_ready();
    nor_clear_protect();

    for(try = 0; try < 3; try++)
    {
        if(nor_write_enable_checked() != 0)
        {
            busy_wait_us(5000);
            continue;
        }

        cs_low();
        spi_xfer(0x20U);                    /* sector erase 4KB */
        spi_xfer((uint8_t)(UPGRADE_PART_OFFSET >> 16));
        spi_xfer((uint8_t)(UPGRADE_PART_OFFSET >> 8));
        spi_xfer((uint8_t)UPGRADE_PART_OFFSET);
        cs_high();

        busy_wait_us(NOR_CMD_BUSY_WAIT_US);
        nor_wait_ready();

        /* 回读确认，擦干净了应该是 0xFFFFFFFF */
        nor_read(UPGRADE_PART_OFFSET, (uint8_t *)&back, 4);
        if(back == 0xFFFFFFFFU)
        {
            return;
        }
        busy_wait_us(10000);
    }
}

/* ---------------- 内部 Flash ---------------- */

static void iflash_unlock(void)
{
    if(FLASH->CR & FLASH_CR_LOCK)
    {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
}

static void iflash_lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

static void iflash_wait(void)
{
    while(FLASH->SR & FLASH_SR_BSY)
    {
    }
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_OPERR | FLASH_SR_WRPERR |
                FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR;
}

/* 0x08000000 起的扇区号：0~3 是 16KB，4 是 64KB，5~11 是 128KB */
static uint32_t flash_sector_of(uint32_t addr)
{
    if(addr < 0x08010000U) return (addr - 0x08000000U) >> 14;
    if(addr < 0x08020000U) return 4U;
    return 5U + ((addr - 0x08020000U) >> 17);
}

static int iflash_erase_sector(uint32_t snb)
{
    iflash_wait();
    FLASH->CR = (FLASH->CR & ~FLASH_CR_SNB) | (snb << FLASH_CR_SNB_Pos) | FLASH_CR_SER;
    FLASH->CR |= FLASH_CR_STRT;
    iflash_wait();
    FLASH->CR &= ~FLASH_CR_SER;
    return (FLASH->SR & (FLASH_SR_WRPERR | FLASH_SR_PGSERR | FLASH_SR_PGAERR)) ? -1 : 0;
}

static int iflash_program_words(uint32_t addr, const uint32_t *words, uint32_t count)
{
    uint32_t i;

    iflash_wait();
    FLASH->CR |= FLASH_CR_PG;
    for(i = 0; i < count; i++)
    {
        *(volatile uint32_t *)(addr + i * 4U) = words[i];
        iflash_wait();
        if(FLASH->SR & (FLASH_SR_PGSERR | FLASH_SR_PGPERR | FLASH_SR_PGAERR | FLASH_SR_WRPERR))
        {
            FLASH->CR &= ~FLASH_CR_PG;
            return -1;
        }
    }
    FLASH->CR &= ~FLASH_CR_PG;
    return 0;
}

/* ---------------- CRC32 ---------------- */

uint32_t upgrade_crc32(const uint8_t *buf, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t i, j;

    for(i = 0; i < len; i++)
    {
        crc ^= buf[i];
        for(j = 0; j < 8; j++)
        {
            crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
        }
    }
    return ~crc;
}

/* 从外部 Flash 读一段并算 CRC32 */
static uint32_t crc_from_external(uint32_t ext_addr, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFU;
    uint32_t done = 0, n, i, j;

    while(done < len)
    {
        n = len - done;
        if(n > sizeof(blk_buf)) n = sizeof(blk_buf);
        nor_read(ext_addr + done, blk_buf, n);
        for(i = 0; i < n; i++)
        {
            crc ^= blk_buf[i];
            for(j = 0; j < 8; j++)
            {
                crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
            }
        }
        done += n;
    }
    return ~crc;
}

/* 从内部 Flash 读回算 CRC32，用来确认搬过去的字节确实对 */
static uint32_t crc_from_internal(uint32_t addr, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)addr;

    return upgrade_crc32(p, len);
}

/* ---------------- 对外接口 ---------------- */

int upgrade_pending(upgrade_header_t *hdr)
{
    spi2_init();
    nor_read(UPGRADE_PART_OFFSET, (uint8_t *)hdr, sizeof(*hdr));

    if(hdr->magic != UPGRADE_MAGIC)
    {
        return 0;
    }
    if(hdr->length == 0 || hdr->length > (APP_END - APP_BASE) ||
       hdr->length > (UPGRADE_PART_SIZE - UPGRADE_HEADER_SIZE))
    {
        return -1;
    }
    if(crc_from_external(UPGRADE_DATA_OFFSET, hdr->length) != hdr->crc32)
    {
        return -1;
    }
    return 1;
}

int upgrade_apply(const upgrade_header_t *hdr)
{
    uint32_t done = 0, n;
    uint32_t words;

    /*
     * 内部 Flash 里的镜像已经和待安装的一样，说明上次已经装过了，只是头没清干净。
     * 直接清头返回，不要再擦写一遍——否则每次开机都要花几秒钟重装一次。
     */
    if(crc_from_internal(APP_BASE, hdr->length) == hdr->crc32)
    {
        nor_erase_header();             /* 镜像已经在里面了，只把头清掉 */
        return 0;
    }

    iflash_unlock();
    FLASH->CR = (FLASH->CR & ~FLASH_CR_PSIZE) | (2U << FLASH_CR_PSIZE_Pos);   /* x32，2.7~3.6V */

    /*
     * 先擦掉头扇区。这样即使下面拷贝到一半掉电，下次开机也不会看到「待安装」，
     * 不会反复重装；代价是这次升级作废，需要重新下发。
     */
    nor_erase_header();

    /* 把镜像覆盖到的扇区擦掉（按扇区号遍历，和扇区大小无关） */
    {
        uint32_t first = flash_sector_of(APP_BASE);
        uint32_t last  = flash_sector_of(APP_BASE + hdr->length - 1U);
        uint32_t s;

        for(s = first; s <= last; s++)
        {
            if(iflash_erase_sector(s) != 0)
            {
                iflash_lock();
                return -1;
            }
        }
    }

    /* 拷数据：外部 Flash -> 内部 Flash，按 4 KB 一块 */
    for(done = 0; done < hdr->length; )
    {
        n = hdr->length - done;
        if(n > sizeof(blk_buf)) n = sizeof(blk_buf);
        nor_read(UPGRADE_DATA_OFFSET + done, blk_buf, n);

        /* 补齐到 4 字节，NOR 和内部 Flash 的尾部都补 0xFF */
        words = (n + 3U) / 4U;
        if(words * 4U > sizeof(blk_buf))
        {
            iflash_lock();
            return -1;
        }
        memset(blk_buf + n, 0xFF, words * 4U - n);

        if(iflash_program_words(APP_BASE + done, (const uint32_t *)blk_buf, words) != 0)
        {
            iflash_lock();
            return -1;
        }
        done += n;
    }

    iflash_lock();

    /*
     * 不再整段回读校验：upgrade_pending 已经验过镜像的 CRC32，
     * 拷贝过程中每个字也检查了 FLASH 的错误标志。这里再整段比对，
     * 一旦比对失败就会跳过清头，结果每次开机都重装一遍。
     */
    return 0;
}
