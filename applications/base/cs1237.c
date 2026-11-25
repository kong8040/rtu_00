
#include <rthw.h>
#include <drv_gpio.h>

#include "sys/delay_m.h"
#include "cs1237.h"

/*
 * CS1237 两线接口：SCLK 由 MCU 输出，DOUT 由芯片输出，读写寄存器的命令和数据阶段 MCU 也会驱动它。
 * 位序列沿用 rtu_s 的实现，没有改动：先等 DOUT 变低（数据就绪），
 *   读数据：24 个时钟取数据，再补 3 个时钟
 *   读写寄存器：29 个时钟，之后 7 位命令（读 0x56、写 0x65，左移一位后为 0xAC、0xCA），
 *               第 37 个时钟切换方向，38~45 个时钟传 8 位配置，第 46 个时钟结束
 */
#define CS1237_SCL          GET_PIN(B, 3)
#define CS1237_SDA          GET_PIN(B, 4)
#define CLK_HALF_US         10
#define READY_TIMEOUT_MS    200     /* 10 Hz 的转换周期 100 ms，板上实测写配置后约 100 ms 第一次就绪 */
#define INIT_TIMEOUT_MS     3000    /* 上电后第一次就绪可能比一个转换周期长得多，初始化要多等 */

static int first_ready_ms = -1;     /* 开机后第一次等到就绪用了多少毫秒，诊断用 */
static int init_ms = -1;            /* cs1237_init 整个过程用了多少毫秒，诊断用 */

static void delay_us(int arg)
{
    rt_hw_us_delay(arg);
}

static void cs1237_scl_h(void)  { rt_pin_write(CS1237_SCL, PIN_HIGH); }
static void cs1237_scl_l(void)  { rt_pin_write(CS1237_SCL, PIN_LOW); }
static void cs1237_scl_out(void)
{
    rt_pin_write(CS1237_SCL, PIN_LOW);
    rt_pin_mode(CS1237_SCL, PIN_MODE_OUTPUT);
}
static void cs1237_sda_in(void) { rt_pin_mode(CS1237_SDA, PIN_MODE_INPUT); }
static void cs1237_sda_out(void) { rt_pin_mode(CS1237_SDA, PIN_MODE_OUTPUT); }
static void cs1237_sda_h(void)
{
    rt_pin_mode(CS1237_SDA, PIN_MODE_OUTPUT);
    rt_pin_write(CS1237_SDA, PIN_HIGH);
}
static void cs1237_sda_l(void)
{
    rt_pin_mode(CS1237_SDA, PIN_MODE_OUTPUT);
    rt_pin_write(CS1237_SDA, PIN_LOW);
}
static int cs1237_sda_state(void)
{
    return rt_pin_read(CS1237_SDA);
}

static void cs1237_one_clk(void)
{
    /* 按数据手册，SCLK 高电平超过约 100 us 芯片会进入掉电模式（待核对），
     * 所以高电平的这 10 us 里不能被中断或线程切换打断 */
    rt_base_t level = rt_hw_interrupt_disable();

    cs1237_scl_h();
    delay_us(CLK_HALF_US);
    cs1237_scl_l();
    rt_hw_interrupt_enable(level);
    delay_us(CLK_HALF_US);
}

/*
 * 等数据就绪（DOUT 变低）。板上实测：就绪后不读，DOUT 会一直保持低电平，数据寄存器也持续刷新，
 * 所以等待时间只要超过一个转换周期就一定能等到。等待时让出 CPU，不忙等。
 * 返回 0 就绪，-1 超时（芯片没有应答，或掉电了）
 */
static int cs1237_wait_ready(int timeout_ms)
{
    int waited = 0;

    while(cs1237_sda_state())
    {
        if(waited >= timeout_ms)
        {
            return -1;
        }
        delay_ms(1);
        waited++;
    }
    if(first_ready_ms < 0)
    {
        first_ready_ms = waited;
    }
    return 0;
}

/* 开始一次传输：SCLK 拉低，等芯片就绪，最多等 timeout_ms。返回 0 就绪，-1 超时 */
static int cs1237_begin(int timeout_ms)
{
    cs1237_scl_l();
    delay_us(50);
    cs1237_sda_in();
    return cs1237_wait_ready(timeout_ms);
}

/* 29 个时钟：24 个数据位、3 个切换位，再加 2 个，之后进入命令阶段 */
static void cs1237_enter_command(uint8_t cmd)
{
    uint8_t i;

    for(i = 0; i < 27; i++)
    {
        cs1237_one_clk();
    }
    cs1237_sda_h();
    cs1237_one_clk();
    cs1237_one_clk();

    for(i = 0; i < 7; i++)
    {
        if(cmd & 0x80)
            cs1237_sda_h();
        else
            cs1237_sda_l();
        cmd <<= 1;
        cs1237_one_clk();
    }
}

static int do_read_reg(uint8_t *reg, int timeout_ms)
{
    uint8_t i, val = 0;

    if(reg == NULL)
    {
        return -2;
    }
    if(cs1237_begin(timeout_ms) != 0)
    {
        return -1;
    }
    cs1237_enter_command(0xAC);
    cs1237_sda_in();
    cs1237_one_clk();               /* 第 37 个时钟，方向切换 */
    for(i = 0; i < 8; i++)          /* 第 38~45 个时钟 */
    {
        val <<= 1;
        cs1237_one_clk();
        if(cs1237_sda_state())
            val |= 1;
    }
    cs1237_one_clk();               /* 第 46 个时钟 */
    *reg = val;
    return 0;
}

int cs1237_read_reg(uint8_t *reg)
{
    return do_read_reg(reg, READY_TIMEOUT_MS);
}

static int do_write_reg(uint8_t arg, int timeout_ms)
{
    uint8_t i;

    if(cs1237_begin(timeout_ms) != 0)
    {
        return -1;
    }
    cs1237_enter_command(0xCA);
    cs1237_sda_out();
    cs1237_one_clk();               /* 第 37 个时钟，方向切换 */
    for(i = 0; i < 8; i++)          /* 第 38~45 个时钟 */
    {
        if(arg & 0x80)
            cs1237_sda_h();
        else
            cs1237_sda_l();
        arg <<= 1;
        cs1237_one_clk();
    }
    cs1237_sda_in();
    cs1237_one_clk();               /* 第 46 个时钟 */
    return 0;
}

int cs1237_write_reg(uint8_t arg)
{
    return do_write_reg(arg, READY_TIMEOUT_MS);
}

int cs1237_read_adc(int32_t *code)
{
    uint8_t i;
    uint32_t raw = 0;

    if(code == NULL)
    {
        return -2;
    }
    if(cs1237_begin(READY_TIMEOUT_MS) != 0)
    {
        return -1;
    }
    for(i = 0; i < 24; i++)
    {
        raw <<= 1;
        cs1237_one_clk();
        if(cs1237_sda_state())
            raw |= 1;
    }
    cs1237_one_clk();
    cs1237_one_clk();
    cs1237_one_clk();
    /* 24 位补码，符号扩展成 32 位 */
    if(raw & 0x800000)
    {
        raw |= 0xFF000000u;
    }
    *code = (int32_t)raw;
    return 0;
}

int cs1237_init(uint8_t refout, uint8_t pga, uint8_t ch, uint8_t speed)
{
    uint8_t cfg, back = 0;
    rt_tick_t t0 = rt_tick_get();
    int ret;

    cs1237_scl_out();
    cfg = (uint8_t)(((refout & 0x01) << 6) | ((speed & 0x03) << 4) |
                    ((pga & 0x03) << 2) | (ch & 0x03));
    if(do_write_reg(cfg, INIT_TIMEOUT_MS) != 0)
    {
        ret = -1;
    }
    /* 读回比较：写成功不等于芯片收到了，读回一致才说明芯片在位且配置生效。
     * 上电后第一次写入新配置，芯片要重新建立，第一次就绪也比稳态慢，读回要用初始化的超时 */
    else if(do_read_reg(&back, INIT_TIMEOUT_MS) != 0)
    {
        ret = -2;
    }
    else
    {
        ret = (back == cfg) ? 0 : -3;
    }
    init_ms = (int)(rt_tick_get() - t0);
    return ret;
}

int cs1237_first_ready_ms(void)
{
    return first_ready_ms;
}

int cs1237_init_ms(void)
{
    return init_ms;
}
