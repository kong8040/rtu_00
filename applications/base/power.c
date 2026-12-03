#include "sys/log.h"
#include "board_adc.h"
#include "power.h"

static power_state_t state;
static volatile int last_mv = -1;

int power_judge(power_state_t *st, int vin_mv)
{
    int opposite;

    /* 中间区间属于回差，不改变状态，也不累计 */
    if(vin_mv < POWER_OUTAGE_MV)
    {
        opposite = !st->outage;
    }
    else if(vin_mv >= POWER_RESTORE_MV)
    {
        opposite = st->outage;
    }
    else
    {
        st->pending = 0;
        return 0;
    }

    if(!opposite)
    {
        st->pending = 0;
        return 0;
    }
    if(++st->pending < POWER_DEBOUNCE)
    {
        return 0;
    }
    st->outage = !st->outage;
    st->pending = 0;
    return 1;
}

void power_poll(void)
{
    int mv = board_vin_mv();

    if(mv < 0)
    {
        return;
    }
    last_mv = mv;
    if(power_judge(&state, mv))
    {
        if(state.outage)
        {
            LOG(ERR, "power outage, VIN %d mV\n", mv);
        }
        else
        {
            LOG(INFO, "power restored, VIN %d mV\n", mv);
        }
    }
}

int power_vin_mv(void)
{
    return last_mv;
}

int power_is_outage(void)
{
    return state.outage;
}
