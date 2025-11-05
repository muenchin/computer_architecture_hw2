#include <stdbool.h>
#include <stdint.h>
#include <string.h>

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

#define TEST_OUTPUT(msg, length) printstr(msg, length)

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

/* Simple integer to decimal string conversion */
static void print_dec(unsigned long val)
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
            *p = '0' + umod(val, 10);
            p--;
            val = udiv(val, 10);
        }
    }

    p++;
    printstr(p, (buf + sizeof(buf) - p));
}


/*==========Function Declaration==========*/
extern uint32_t uf8_decode(uint8_t in);
extern uint8_t uf8_encode(uint32_t in);

/*==========Test Suite==========*/
static void test_hw1b(void)
{
    int32_t previous_value = -1;
    bool passed = true;

    for (int i = 0; i < 256; i++) {
        uint8_t fl = i;
        int32_t value = uf8_decode(fl);
        uint8_t fl2 = uf8_encode(value);
        
        if (fl != fl2) {
            print_hex(fl);
            TEST_LOGGER(": produces value");
            print_dec(value);
            TEST_LOGGER("encodes back to");
            print_hex(fl2);
            TEST_LOGGER("\n");

            passed = false;
        }

        if (value <= previous_value) {
            print_hex(fl);
            TEST_LOGGER(": value"); 
            print_dec(value); 
            TEST_LOGGER("<= previous_value") 
            print_hex(previous_value);
            TEST_LOGGER("\n");

            passed = false;
        }

        previous_value = value;
    }

    TEST_LOGGER(" hw1b: ");
    if (passed){
        TEST_LOGGER("PASSED\n")
    }else{
        TEST_LOGGER("FAILED\n");
    }
}

int main(void){
    /*Use function in perfcounter to get cycle count and instruction count*/
    /*Defined by using end value minus start value*/
    uint64_t start_cycle, end_cycle, cycle_count;
    uint64_t start_inst, end_inst, inst_count;

    start_cycle = get_cycles();
    start_inst = get_instret();
    
    test_hw1b();
    
    end_cycle = get_cycles();
    end_inst = get_instret();

    cycle_count = end_cycle - start_cycle;
    inst_count = end_inst - start_inst;

    TEST_LOGGER(" Cycles: " );
    print_dec((unsigned long) cycle_count );
    TEST_LOGGER("\n");

    TEST_LOGGER(" Instructions: ");
    print_dec((unsigned long) inst_count );
    TEST_LOGGER("\n");

    TEST_LOGGER("=== All Tests Completed ===");

    return 0;
}