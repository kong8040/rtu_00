
#include <stdint.h>

#include "common/common.h"
#include "base/io.h"
#include "base/ai.h"
#include "mb_slave_bll.h"

#define SLOT_NUM            32      /* AI、温度、脉冲每类的槽位数 */
#define REG_PER_SLOT        2       /* 一个 32 位值占 2 个寄存器 */
#define AI_REG_BASE         0
#define TEMP_REG_BASE       (AI_REG_BASE + SLOT_NUM * REG_PER_SLOT)
#define PULSE_REG_BASE      (TEMP_REG_BASE + SLOT_NUM * REG_PER_SLOT)
#define INPUT_REG_TOTAL     (PULSE_REG_BASE + SLOT_NUM * REG_PER_SLOT)

static mb_slave_ops_t ops;

static int read_coil(uint16_t addr)
{
    int ret;

    if(addr >= io_do_count()) return 0;
    ret = read_digital(DO_TYPE, (uint8_t)addr);
    return ret < 0 ? -1 : (ret ? 1 : 0);
}

static int read_discrete(uint16_t addr)
{
    int ret;

    if(addr >= io_di_count()) return 0;
    ret = read_digital(DI_TYPE, (uint8_t)addr);
    return ret < 0 ? -1 : (ret ? 1 : 0);
}

static int write_coil(uint16_t addr, int on)
{
    /* 协议核心已按 coil_write_num 拦截越界地址 */
    return write_digital((uint8_t)addr, on ? GPIO_HIGH : GPIO_LOW) < 0 ? -1 : 0;
}

/* 取一个槽位的 32 位值（补码形式）。返回 0 成功，负数表示数据源故障 */
static int read_slot(uint16_t reg, uint32_t *value)
{
    uint16_t slot;
    float f;
    double x;
    int32_t v;
    uint32_t pulse;

    *value = 0;
    if(reg < TEMP_REG_BASE)
    {
        slot = (reg - AI_REG_BASE) / REG_PER_SLOT;
        if(slot >= ai_count()) return 0;
        if(read_analog((uint8_t)slot, &f) < 0) return -1;
        x = (double)f * 1000.0;
        if(x >= 2147483647.0) v = INT32_MAX;
        else if(x <= -2147483648.0) v = INT32_MIN;
        else v = (int32_t)(x + (x >= 0 ? 0.5 : -0.5));
        *value = (uint32_t)v;
    }
    else if(reg >= PULSE_REG_BASE)
    {
        slot = (reg - PULSE_REG_BASE) / REG_PER_SLOT;
        if(slot >= io_di_count()) return 0;
        if(read_pulse((uint8_t)slot, &pulse) < 0) return -1;
        *value = pulse;
    }
    /* 温度通道还没有数据，保持 0 */
    return 0;
}

static int read_input_regs(uint16_t addr, uint16_t num, uint16_t *out)
{
    uint16_t i, reg, slot, last_slot = 0xFFFF;
    uint32_t value = 0;

    for(i = 0; i < num; i++)
    {
        reg = addr + i;
        slot = reg / REG_PER_SLOT;
        /* 同一个槽位的两个寄存器共用一次采样，高字和低字不会来自两个时刻 */
        if(slot != last_slot)
        {
            if(read_slot(reg, &value) < 0) return -1;
            last_slot = slot;
        }
        out[i] = (reg % REG_PER_SLOT == 0) ? (uint16_t)(value >> 16) : (uint16_t)value;
    }
    return 0;
}

const mb_slave_ops_t *mb_slave_bll_ops(void)
{
    ops.coil_num = MAX_DO_NUM;
    ops.coil_write_num = (uint16_t)io_do_count();
    ops.discrete_num = MAX_DI_NUM;
    ops.input_reg_num = INPUT_REG_TOTAL;
    ops.read_coil = read_coil;
    ops.read_discrete = read_discrete;
    ops.read_input_regs = read_input_regs;
    ops.write_coil = write_coil;
    return &ops;
}
