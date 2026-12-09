#include <rtthread.h>
#include <stm32f4xx.h>

#include "boot_upgrade.h"

/*
 * Bootloader 第一步：校验 app 并向 app 跳转。
 *
 * 地址规划：
 *   0x08000000 ~ 0x0800FFFF  boot（64 KB）
 *   0x08010000 ~ 0x0807FFFF  app（448 KB）
 *
 * app 的向量表在 0x08010000：[0] 是初始 SP，[4] 是复位向量。
 * 跳转前要关中断、关 SysTick、设 VTOR、重新装载 MSP，然后跳到复位向量。
 * app 自己的 SystemInit 会把 VTOR 设成 0x08010000（见 USER_VECT_TAB_ADDRESS）。
 *
 * 当前版本没有升级功能：app 有效就跳，无效就停在这里。
 * 下一步（第二步）会改成：无效时等待串口升级，把镜像校验后写进 app 区。
 */

#define APP_BASE            0x08010000U
#define APP_END             0x08080000U
#define SRAM_BASE_ADDR      0x20000000U
#define SRAM_END_ADDR       0x20020000U    /* 128 KB SRAM，不含 CCM */


/* RT-Thread 启动流程要求板级初始化钩子；boot 不需要控制台和堆，留空 */
void rt_hw_board_init(void)
{
}

/*
 * boot 不配时钟：保持复位默认的 HSI 16 MHz。
 * app 的 system_stm32f4xx.c 里 SystemInit 会设置 VTOR 和 FPU，真正的 PLL 配置在
 * board.c 的 SystemClock_Config()，由 rt_hw_board_init 调用。实测从 boot 跳过去以后
 * 那段配置没有生效（RCC->CFGR 仍是 0，系统停在 16 MHz），app 因此初始化失败。
 * 所以由 boot 用直接写寄存器的方式把时钟配到和 app 完全一样的 168 MHz，
 * app 的 HAL_RCC_OscConfig 看到 PLL 已经按相同参数在跑，会直接返回 HAL_OK。
 */
uint32_t SystemCoreClock = 16000000U;

void SystemInit(void)
{
    /*
     * 打开 FPU（CP10/CP11 全访问）。必须做：整个工程是按硬件浮点编译的
     * （-mfpu=fpv4-sp-d16 -mfloat-abi=hard），FPU 没使能时只要执行一条浮点
     * 指令就触发 UFSR.NOCP（CFSR = 0x00080000）HardFault。
     * CubeMX 的 SystemInit 里本来就有这段，boot 自己实现 SystemInit 时要补上。
     */
    SCB->CPACR |= ((3UL << 10 * 2) | (3UL << 11 * 2));
}

/* HSI 16 MHz -> PLL M=8 / N=168 / P=2 -> 168 MHz，与 board.c 的 SystemClock_Config 一致 */
static void clock_config_168m(void)
{
    /* 打开 PWR 时钟，选电压档 1（168 MHz 必需） */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | (3U << PWR_CR_VOS_Pos);

    /* 先切回 HSI，保证改 PLL 时 SYSCLK 不依赖 PLL */
    RCC->CFGR &= ~RCC_CFGR_SW;
    while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI)
    {
    }

    /* 关 PLL，写参数，再开 */
    RCC->CR &= ~RCC_CR_PLLON;
    while(RCC->CR & RCC_CR_PLLRDY)
    {
    }
    RCC->PLLCFGR = (7U << RCC_PLLCFGR_PLLQ_Pos) |          /* Q=7   */
                   (0U << RCC_PLLCFGR_PLLSRC_Pos) |        /* HSI   */
                   (0U << RCC_PLLCFGR_PLLP_Pos) |          /* P=2   */
                   (168U << RCC_PLLCFGR_PLLN_Pos) |        /* N=168 */
                   (8U << RCC_PLLCFGR_PLLM_Pos);           /* M=8   */
    RCC->CR |= RCC_CR_PLLON;
    while((RCC->CR & RCC_CR_PLLRDY) == 0)
    {
    }

    /* 168 MHz 需要 5 个等待周期；AHB=/1、APB1=/4、APB2=/2 */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_5WS;
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) |
                RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2;

    /* 切到 PLL 并等它生效 */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
    {
    }

    SystemCoreClock = 168000000U;
}


static int app_is_valid(void)
{
    uint32_t sp = *(volatile uint32_t *)APP_BASE;
    uint32_t pc = *(volatile uint32_t *)(APP_BASE + 4);

    /* 初始 SP 必须落在 SRAM 范围内（对齐到 8 字节） */
    if(sp < SRAM_BASE_ADDR || sp > SRAM_END_ADDR || (sp & 0x7U) != 0)
    {
        return 0;
    }
    /* 复位向量必须落在 app 区内，并且是 Thumb 地址（最低位为 1） */
    if(pc <= APP_BASE || pc >= APP_END || (pc & 0x1U) == 0)
    {
        return 0;
    }
    return 1;
}

static void jump_to_app(uint32_t sp, uint32_t pc)
{
    /*
     * 用内联汇编完成最后的跳转。C 语言里走函数指针 + __set_MSP 这条路，
     * armclang 有可能把地址的最低位（Thumb 位）弄丢，实测会触发
     * UFSR.INVSTATE（CFSR = 0x00080000）：CPU 以为要切到 ARM 状态。
     * 汇编里直接 bx 到带 Thumb 位的地址最稳。
     */
    __disable_irq();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    /* app 的向量表 */
    SCB->VTOR = APP_BASE;

    __asm volatile ("msr msp, %0" :: "r" (sp) : "memory");
    __asm volatile ("bx  %0" :: "r" (pc | 1U) : "memory");

    while(1)
    {
    }
}

int main(void)
{
    uint32_t sp, pc;
    upgrade_header_t hdr;

    /* 先把时钟配到和 app 一致的 168 MHz，再跳转 */
    clock_config_168m();

    /*
     * 有升级镜像就装上去。upgrade_pending 会先校验整段镜像的 CRC32，
     * 校验不过就不动 app 区——所以这里失败也只是保持旧 app，不会把板子搞砖。
     */
    if(upgrade_pending(&hdr) == 1)
    {
        (void)upgrade_apply(&hdr);
    }

    if(!app_is_valid())
    {
        /* 第二步会改成等待串口升级；现在先进死循环，方便用 J-Link 接管 */
        while(1)
        {
        }
    }

    sp = *(volatile uint32_t *)APP_BASE;
    pc = *(volatile uint32_t *)(APP_BASE + 4);
    jump_to_app(sp, pc);

    return 0;
}
