
#ifndef _DATA_H_
#define _DATA_H_

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#pragma pack(push, 4)

enum
{
    BOOL_TYPE = 0,
    UINT8_TYPE,
    INT8_TYPE,
    UINT16_TYPE,
    INT16_TYPE,
    UINT32_TYPE,
    INT32_TYPE,
    FLOAT_TYPE,
    UINT64_TYPE,
    INT64_TYPE,
    DOUBLE_TYPE,
    STRING_TYPE,
    WORD_BIT_TYPE
};

enum
{
    AB = 0,
    BA,
    ABCD,
    BADC,
    CDAB,
    DCBA
};

typedef struct 
{
    uint8_t b;
    uint8_t a;
}st16_t;
typedef struct 
{
    uint8_t d;
    uint8_t c; 
    uint8_t b;
    uint8_t a;
}st32_t;
typedef struct 
{
    uint8_t h;
    uint8_t g;
    uint8_t f;
    uint8_t e;
    uint8_t d;
    uint8_t c; 
    uint8_t b;
    uint8_t a;
}st64_t;

typedef union
{
    bool bool_data;
    uint8_t u8_data;
    int8_t i8_data;
    uint16_t u16_data;
    int16_t i16_data;
    uint32_t u32_data;
    int32_t i32_data;
    float float_data;
    uint64_t u64_data;
    int64_t i64_data;
    double double_data;

    st16_t st16;
    st32_t st32;
    st64_t st64;
}numerical_data_t;
typedef struct
{
#ifdef SUPPORT_PROTO_STR_TYPE
    char str[32];
#else
    char str[10];
#endif
}str_data_t;
typedef struct 
{
    int status;
    uint8_t type;
    float ratio;
    time_t time;
    numerical_data_t n_data;
    str_data_t s_data;
}data_t;

#pragma pack(pop)

#endif