#include <stdint.h>
#include "rsqrt_org.h"


static const uint32_t rsqrt_table[32] = {
    65536, 46341, 32768, 23170, 16384,  /* 2^0 to 2^4 */
    11585,  8192,  5793,  4096,  2896,  /* 2^5 to 2^9 */
     2048,  1448,  1024,   724,   512,  /* 2^10 to 2^14 */
      362,   256,   181,   128,    90,  /* 2^15 to 2^19 */
       64,    45,    32,    23,    16,  /* 2^20 to 2^24 */
       11,     8,     6,     4,     3,  /* 2^25 to 2^29 */
        2,     1                         /* 2^30, 2^31 */
};

/*計算0的個數*/
static int clz(uint32_t x)
{
    if (x == 0) return 32;
    
    int n = 0;
    if((x & 0xFFFF0000) == 0) {n += 16; x <<= 16;}
    if((x & 0xFF000000) == 0) {n += 8; x <<= 8;}
    if((x & 0xF0000000) == 0) {n += 4; x <<= 4;}
    if((x & 0xC0000000) == 0) {n += 2; x <<= 2;}
    if((x & 0x80000000) == 0) {n += 1;}
    return n;
}

// typedef struct {
//     uint32_t lo;     // low 32 bits
//     uint32_t hi;     // high 32 bits
// } uint64_result_t;

static void mul32(uint64_result_t *result, uint32_t a, uint32_t b) // can't use uint64_t for size optimization
{
    result->lo = 0;         // initialization
    result->hi = 0;

    uint32_t a_lo = a;      // low 32 bits of a
    uint32_t a_hi = 0;      // high 32 bits of a, it's 0 at the beginning because 'a' have only 32 bits
    // so 'a' is then seen as 64-bit number

    for (int i = 0; i < 32; i++){   // check every single bit of 'b' from low to high
        if (b & 1U){    // check if the LSB of 'b' is 1
            uint32_t old_lo = result->lo;   // save previous results of result->lo
            result->lo += a_lo;     // if true, this indicates that we should add " the currently shifted 'a' "
            if (result->lo < old_lo){   // carry check, if result->lo become smaller after adding a_lo
                // it means overflow has occured
                result->hi++;       // so we have to add the carry to high 32 bits
            }
            result->hi += a_hi;     // add high 32 bits of a to high 32 bits of the result
        }
        // then shift left 'a' to prepare for the next round
        a_hi = (a_hi << 1) | (a_lo >> 31); // this step puts the MSB of a_lo to the LSB of a_hi
        a_lo = a_lo << 1;
        b >>= 1;    // also shift right 'b' for the next round
    }
}


uint32_t fast_rsqrt(uint32_t x)
{
    if (x == 0) return 0xFFFFFFFF; // Return Inf
    if (x == 1) return 65536;

    int exp = 31 - clz(x);
    uint32_t y = rsqrt_table[exp];

    if (x > (1u << exp))
    {
        uint32_t y_next = (exp < 31) ? rsqrt_table[exp + 1] : 0;
        uint32_t delta = y - y_next;

        // uint32_t frac = (uint32_t) ((((uint64_t)x - (1UL << exp)) << 16) >> exp);   // 改寫
        uint32_t frac = ((x - (1u << exp)) << 16) >> exp;

        y -= (uint32_t) ((delta * frac) >> 16);
    }

    for (int iter = 0; iter < 2; iter++){
        uint64_result_t y2_result;
        mul32(&y2_result, y, y); 
        uint32_t y2 = y2_result.lo;

        uint64_result_t xy2_temp;
        mul32(&xy2_temp, x, y2);
        uint32_t xy2 = (xy2_temp.hi << 16) | (xy2_temp.lo >> 16);

        uint64_result_t y_temp;
        mul32(&y_temp, y, (3u << 16) - xy2);

        uint32_t result = (y_temp.hi << 15) | (y_temp.lo >> 17);
        
        y = result;
    }

    return y;
}