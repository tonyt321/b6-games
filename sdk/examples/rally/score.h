#pragma once
#include <stdint.h>

static int number(int i,int j,int value)
{
    static const uint16_t digits[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
    if ((unsigned)i>=21 || (unsigned)j>=15 || (i>=9 && i<12)) return 0;
    unsigned digit=i>=12?value%10:value/10;
    return (digits[digit]>>(14-j/3*3-i%12/3))&1;
}
