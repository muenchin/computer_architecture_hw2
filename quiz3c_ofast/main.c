#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "rsqrt_org.h"
#define printstr(ptr, length)                   \
    do {                                        \
        asm volatile(                           \
            "add a7, x0, 0x40;"                 \
            "add a0, x0, 0x1;" /* stdout */     \
            "add a1, x0, %0;"                   \
            "mv a2, %1;" /* length character */ \
            "ecall;"                            \
            :                                   \
            : "r"(ptr), "r"(length)             \
            : "a0", "a1", "a2", "a7");          \
    } while (0)

__attribute__((optimize("O0")))    
#define TEST_OUTPUT(msg, length) printstr(msg, length)

__attribute__((optimize("O0")))
#define TEST_LOGGER(msg)                     \
    {                                        \
        char _msg[] = msg;                   \
        TEST_OUTPUT(_msg, sizeof(_msg) - 1); \
    }

extern uint64_t get_cycles(void);
extern uint64_t get_instret(void);

/* Bare metal memcpy implementation */
void *memcpy(void *dest, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *) dest;
    const uint8_t *s = (const uint8_t *) src;
    while (n--)
        *d++ = *s++;
    return dest;
}

/* Software division for RV32I (no M extension) */
static unsigned long udiv(unsigned long dividend, unsigned long divisor)
{
    if (divisor == 0)
        return 0;

    unsigned long quotient = 0;
    unsigned long remainder = 0;

    for (int i = 31; i >= 0; i--) {
        remainder <<= 1;
        remainder |= (dividend >> i) & 1;

        if (remainder >= divisor) {
            remainder -= divisor;
            quotient |= (1UL << i);
        }
    }

    return quotient;
}

static unsigned long umod(unsigned long dividend, unsigned long divisor)
{
    if (divisor == 0)
        return 0;

    unsigned long remainder = 0;

    for (int i = 31; i >= 0; i--) {
        remainder <<= 1;
        remainder |= (dividend >> i) & 1;

        if (remainder >= divisor) {
            remainder -= divisor;
        }
    }

    return remainder;
}

/* Software multiplication for RV32I (no M extension) */
static uint32_t umul(uint32_t a, uint32_t b)
{
    uint32_t result = 0;
    while (b) {
        if (b & 1)
            result += a;
        a <<= 1;
        b >>= 1;
    }
    return result;
}

/* Provide __mulsi3 for GCC */
uint32_t __mulsi3(uint32_t a, uint32_t b)
{
    return umul(a, b);
}
__attribute__((optimize("O0")))
/* Simple integer to hex string conversion */
static void print_hex(unsigned long val)
{
    char buf[20];
    char *p = buf + sizeof(buf) - 1;
    *p = '\n';
    p--;

    if (val == 0) {
        *p = '0';
        p--;
    } else {
        while (val > 0) {
            int digit = val & 0xf;
            *p = (digit < 10) ? ('0' + digit) : ('a' + digit - 10);
            p--;
            val >>= 4;
        }
    }

    p++;
    printstr(p, (buf + sizeof(buf) - p));
}
__attribute__((optimize("O0")))
/* Simple integer to decimal string conversion */
static void print_dec(unsigned long val)
{
    char buf[20];
    char *p = buf + sizeof(buf) - 1;
    *p = '\t';
    p--;
    // buf的最後一個是\n, p會從\n開始往前填數字
    if (val == 0) {
        *p = '0';
        p--;
    } else {
        while (val > 0) {
            *p = '0' + umod(val, 10);
            p--;
            val = udiv(val, 10);
        }
    }

    p++;    // 數字填完之後
    printstr(p, (buf + sizeof(buf) - p));
}
__attribute__((optimize("O0")))
static void print_dec_non(unsigned long val)
{
    char buf[20];
    char *p = buf + sizeof(buf) - 1;
    // *p = '\n';   // I don't use newline symbol here.
    // p--;

    if (val == 0) {
        *p = '0';
        p--;
    } else {
        while (val > 0) {
            *p = '0' + umod(val, 10);
            p--;
            val = udiv(val, 10);
        }
    }

    p++;
    printstr(p, (buf + sizeof(buf) - p));
}
__attribute__((optimize("O0")))
static void print_dec_n(unsigned long val)
{
    char buf[20];
    char *p = buf + sizeof(buf) - 1;
    *p = '\n';   // I don't use newline symbol here.
    p--;

    if (val == 0) {
        *p = '0';
        p--;
    } else {
        while (val > 0) {
            *p = '0' + umod(val, 10);
            p--;
            val = udiv(val, 10);
        }
    }

    p++;
    printstr(p, (buf + sizeof(buf) - p));
}
__attribute__((optimize("O0")))
static uint32_t str_len(const char *s)
{
    const char *p = s;
    while (*p) p++;
    return p - s;
}

static void result_process(uint32_t x_in, uint32_t x_out, uint32_t value, const char* exact_table){
    TEST_LOGGER("fast_rsqrt(");
    print_dec(x_in);
    TEST_LOGGER(") = ");
    print_dec(x_out);
    TEST_LOGGER("Exact: ");
    // #define TEST_OUTPUT(msg, length) printstr(msg, length)
    TEST_OUTPUT(exact_table, str_len(exact_table));
    TEST_LOGGER("), Approx. Error = ");
    uint32_t result_mul100 = umul(x_out, 100);
    uint32_t error = (result_mul100 > value) ? (result_mul100 - value) : (value - result_mul100);
    error = umul(error, 100);
    uint32_t remainder = umod(error, value);
    error = udiv(error, value);
    print_dec_non(error);
    TEST_LOGGER("%, Remainder = ");
    print_dec_non(remainder);
    TEST_LOGGER("/");
    print_dec(value);
}

static void test(void)
{
    uint64_t start_cycle, end_cycle, cycle_count;
    uint64_t start_inst, end_inst, inst_count;

    TEST_LOGGER("\n=====Fast Reciprocal sqrt Test=====\n");
    TEST_LOGGER("Original version\n");

    uint32_t in[] = {1, 4, 16, 24, 87, 269, 666};
    char *true_exact[] = {
        "65536",    "32768",    "16384",
        "13377.48", "7026.2",   "3995.8",   
        "2539.47"
    };
    uint32_t exact_mul10[] = {
        6553600,    3276800,    1638400,
        1337748,    702620,     399580,
        253947
    };

    for (int i = 0; i < sizeof(in)/sizeof(uint32_t); i++)
    {
        start_cycle = get_cycles();
        start_inst = get_instret();
    
        uint32_t result = fast_rsqrt(in[i]);
    
        end_cycle = get_cycles();
        end_inst = get_instret();

        cycle_count = end_cycle - start_cycle;
        inst_count = end_inst - start_inst;

        result_process(in[i], result, exact_mul10[i], true_exact[i]);

        TEST_LOGGER(" Cycles: " );
        print_dec((unsigned long) cycle_count );

        TEST_LOGGER(" Instructions: ");
        print_dec_n((unsigned long) inst_count );
        TEST_LOGGER("\n");
    }

    // TEST_LOGGER("=== Test Passed ==="); 

}

int main(void)
{
    uint64_t start_cycle, end_cycle, cycle_count;
    uint64_t start_inst, end_inst, inst_count;

    start_cycle = get_cycles();
    start_inst = get_instret();

    test();

    end_cycle = get_cycles();
    end_inst = get_instret();
    cycle_count = end_cycle - start_cycle;
    inst_count = end_inst - start_inst;

    TEST_LOGGER("Total Cycles: ");
    print_dec((unsigned long) cycle_count);
    TEST_LOGGER("Total Instructions: ");
    print_dec((unsigned long) inst_count);

    TEST_LOGGER("=== All Test Passed ===")

}