#pragma once
#define FIELD_LANDING_ACTIONS 1
static bool field_carry_gate(uint64_t motion,uint64_t flags,uint64_t blocks,bool level)
{
    if ((motion&0x10002)!=2 || (flags&((1ull<<34)|(1ull<<5)))) return false;
    if (!blocks || !(blocks&(blocks-1))) return true;
    /* Carried-object samples from build 25480438. Keep other paired blocks excluded. */
    return level && blocks==0x2000004000ull && (flags&0x200000000000ull) &&
        (motion&0x2000ull) && (flags&0x2000000000000ull)==0;
}

static bool field_landing_retry(uint64_t flags,bool level,bool descending,bool busy)
{
    return level && !descending && !busy && (flags&((1ull<<34)|(1ull<<5)))!=0;
}

typedef enum { FIELD_LAND_WAIT, FIELD_LAND_RETRY, FIELD_LAND_POSE, FIELD_LAND_DROP } FieldLanding;
static FieldLanding field_landing_step(bool same,bool observed,bool level,bool descending,bool busy,
                                      uint64_t flags,bool retried,bool expired)
{
    if (!same || expired) return FIELD_LAND_DROP;
    if (!observed || !level || descending || busy) return FIELD_LAND_WAIT;
    if (field_landing_retry(flags,level,descending,busy)) return retried?FIELD_LAND_WAIT:FIELD_LAND_RETRY;
    return FIELD_LAND_POSE;
}
