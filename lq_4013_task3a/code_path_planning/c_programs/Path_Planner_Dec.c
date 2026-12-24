/*
* Logic Quest (LQ): Task 3A Path Planner with Decryption
*
* Computes the shortest path on the Logic Quest arena (nodes N1..N36), with the
* line weights of Figure 1 on the Task 3A page: straight line 5, ring arcs
* 7 / 11 / 15 / 19 (inner ring to outermost ring), wavy line N1-N36 100.
*
* Inputs : current_node, next_node, is_encrypted
*   current_node     : where the bot is, 1..36. The path starts here.
*                      At the first location the bot is in the start box, N35.
*   is_encrypted = 0 : next_node is a node number.
*                      Path: current_node -> next_node.
*   is_encrypted = 1 : next_node is the 8-byte encrypted code, encrypted with
*                      PRESENT-80.
*                      Path: current_node -> the drop node in the block.
*
* Decrypted code (8 bytes, byte 0 first):
*   byte 0     : done flag (1 = last block: no pick-up after this drop)
*   byte 1..5  : message, 5 ASCII characters (0x00 = no character)
*   byte 6     : next pick-up node 1..36 (not used when the done flag is 1)
*   byte 7     : drop node 1..36 for this block
*   e.g. message "HELLO", drop at N26, then pick up at N12
*        -> 00 48 45 4C 4C 4F 0C 1A = 0048454C4C4F0C1A
*
* Outputs:
*   is_encrypted = 0 : the path from current_node to next_node.
*   is_encrypted = 1 : the message (message[]) and the path from current_node
*                      to the drop node. When the done flag is 0, the inputs
*                      for the next run are written too:
*                          IS_ENCRYPTED = 0
*                          CURRENT_NODE = the drop node
*                          NEXT_NODE    = the next pick-up node
*                      When the done flag is 1, the inputs are left as they are.
*
* Output (PC), read by test.sh line by line:
*   is_encrypted = 0     is_encrypted = 1, done = 0     is_encrypted = 1, done = 1
*   35                   Message : HELLO                Message : BYE
*   ...                  7                              7
*   7                    ...                            ...
*                        26                             26
*                        Next current_node : 26         Done
*                        Next next_node : 12
*   The path is one node per line, first node first. The message line shows
*   the non-zero message bytes as characters. The code at the end of main
*   prints all of this from message[], path_planned[], idx and the inputs
*   written for the next run.
*
* Debug prints: start every debug line with "dbg:" (see Functions Usage
*   below). test.sh and the evaluator skip the lines that start with "dbg:".
*   Any other extra line counts as part of your output and makes it wrong.
*
* PRESENT-80 (the cipher used for the encrypted codes):
*   block 64 bits, key 80 bits = A1 B2 C3 D4 E5 F6 07 18 29 3A (PRESENT_KEY_* below),
*   31 rounds. See the Task 3A page for the full description of the encryption;
*   your program has to do the reverse.
*
* Data memory ranges (used on the RISC-V CPU, Task 3B):
*   0x02000000 .. 0x0200000F : inputs
*   0x02000010 .. 0x0200001F : outputs (0x0200001C = CPU_DONE)
*   0x02000020 and up        : working memory, stack at the top
*
* Inputs  : ENCRYPTED_HI (0x02000000)  encrypted block, bytes 0..3 (first 8 hex digits)
*           ENCRYPTED_LO (0x02000004)  encrypted block, bytes 4..7 (last 8 hex digits)
*           IS_ENCRYPTED (0x02000008)  0 or 1                            } written for
*           NEXT_NODE    (0x0200000C)  next node, when IS_ENCRYPTED = 0   } the next run
*           CURRENT_NODE (0x0200000D)  current node (where the bot is)    } when done = 0
* Outputs : MESSAGE_0..4 (0x02000010 .. 0x02000014)  message, block bytes 1..5
*           NODE_POINT   (0x02000018)  every node of the path, written in order
*           CPU_DONE     (0x0200001C)  = 1 when finished
*
* Make sure you don't change anything outside the "Add your code here" sections.
*/

#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <limits.h>

// PRESENT-80 key: A1 B2 C3 D4 E5 F6 07 18 29 3A
#define PRESENT_KEY_HI  0xA1B2C3D4   // key bits 79..48
#define PRESENT_KEY_MID 0xE5F60718   // key bits 47..16
#define PRESENT_KEY_LO  0x293A       // key bits 15..0

#ifdef __linux__ // for host pc

    #include <stdio.h>

    void _put_byte(char c) { putchar(c); }

    void _put_str(char *str) {
        while (*str) {
            _put_byte(*str++);
        }
    }

    void print_output(uint8_t num) {
        if (num == 0) {
            putchar('0'); // if the number is 0, directly print '0'
            _put_byte('\n');
            return;
        }

        // convert the integer to a string
        char buffer[20];
        uint8_t index = 0;

        while (num > 0) {
            buffer[index++] = '0' + num % 10; // convert the last digit to its character representation
            num /= 10;                        // move to the next digit
        }
        // print the characters in reverse order (from right to left)
        while (index > 0) { putchar(buffer[--index]); }
        _put_byte('\n');
    }

    void _put_value(uint8_t val) { print_output(val); }

    // print a 32-bit value as 8 hex digits and a newline (e.g. the decrypted block)
    void _put_hex(uint32_t val) { printf("%08X\n", (unsigned int)val); }

    // read 16 hex digits into two 32-bit words, returns 0 if the text is not 16 hex digits
    int read_block(const char *hex, uint32_t *hi, uint32_t *lo) {
        uint32_t word[2] = { 0, 0 };
        if (hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) hex += 2;
        for (int n = 0; n < 16; n++) {
            char c = hex[n];
            uint32_t d;
            if      (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            else return 0;
            word[n >> 3] = (word[n >> 3] << 4) | d;
        }
        if (hex[16] != '\0') return 0;
        *hi = word[0];
        *lo = word[1];
        return 1;
    }

    /*
     * On the PC there is no data memory at 0x02000000, so MEM32(address) is a
     * normal array (one entry per 32-bit word). On the CPU it is the real
     * data memory. Either way, MEM32(0x02000020) reads the same place.
     */
    static uint32_t pc_data_mem[128];
    #define MEM32(addr)  (pc_data_mem[((addr) - 0x02000000u) >> 2])

#else  // for the test device

    void _put_byte(char c) { }
    void _put_value(uint8_t val) { }
    void _put_hex(uint32_t val) { }
    void _put_str(char *str) { }

    #define MEM32(addr)  (*(volatile uint32_t *)(addr))

#endif

/*
Functions Usage

To print while debugging, use the functions below, not printf().
On the PC they print. On the CPU they are empty, so they cost nothing there
and the same file still builds with generatehex.sh.

for a character: _put_byte('A');                        (putchar() on the PC)
for newline:     _put_byte('\n');
for string:      _put_str("your string here");
for number:      _put_value(your_number_here);           0 to 255, then a newline
for 32 bits:     _put_hex(your_32_bit_value_here);       8 hex digits, then a newline

Start every debug line with "dbg:" and end it with a newline (_put_value
and _put_hex end the line for you). test.sh and the evaluator skip the
lines that start with "dbg:", so these prints can stay in the file you
submit. Any other line you print counts as part of your output (see
"Output (PC)" at the top) and makes it wrong.

Examples:
        _put_str("dbg: start_point = ");     _put_value(start_point);
        _put_str("dbg: end_point = ");       _put_value(end_point);
        _put_str("dbg: ENCRYPTED_HI = ");    _put_hex(ENCRYPTED_HI);    // encrypted block, bytes 0..3
        _put_str("dbg: ENCRYPTED_LO = ");    _put_hex(ENCRYPTED_LO);    // encrypted block, bytes 4..7
        _put_str("dbg: first character = "); _put_byte(message[0]); _put_byte('\n');
        _put_str("dbg: Hello World!\n");

*/

// Custom Functions

// ############# Add your code here #############

/*
 * DATA MEMORY USED: the nodes of the path in the boilerplate's path_planned[]
 * (at most 13 bytes) and nothing else. No .data, .bss or .rodata, no working
 * memory array, and main pushes no register on the stack.
 *
 * How that is achieved
 *   1. No helper functions. Everything is a macro expanded in main, so main
 *      calls nothing and never has to save its return address.
 *   2. Few live values. At every point fewer values are alive than the CPU
 *      has caller-saved registers (a0-a7, t0-t6 = 15), so the compiler never
 *      needs a callee-saved register (each one costs a 4-byte push). Values
 *      are packed together for that: the round and nibble counters sit in
 *      the unused half of a key word, the path length and the message in lo.
 *   3. Only one-instruction constants inside loops. A constant that needs
 *      lui + addi, or that is used as a mask or compared against, is moved
 *      out of the loop by the compiler and then holds a register for the
 *      whole loop. So every table entry below is a multiple of 4096 (one
 *      lui, loaded straight into its variable), masks fit in 12 bits, and
 *      loop tests compare against zero.
 *   4. Tables are immediates selected by bit tests, never by ==, so the
 *      compiler cannot turn them into a lookup table in the program image.
 *
 * Checked with riscv64-unknown-elf-gcc 9.3, 10.2, 13.2 and 14.2 (-Os -flto,
 * as generatehex.sh builds it): main pushes nothing with any of them.
 */

/* pick one of 2 / 4 / 8 values with the low bits of i */
#define PICK2(i, a, b)                   (((i) & 1u) ? (b) : (a))
#define PICK4(i, a, b, c, d)             (((i) & 2u) ? PICK2(i, c, d) : PICK2(i, a, b))
#define PICK8(i, a, b, c, d, e, f, g, h) (((i) & 4u) ? PICK4(i, e, f, g, h) : PICK4(i, a, b, c, d))

/* ---------------- PRESENT S-box ----------------
 * Four 4-bit entries per constant, entry 0 lowest, the whole constant
 * shifted left by 12 so that it is a single lui. Each ..._AT_12(x) leaves
 * the entry for x in bits 15..12 of its result (other entries above it).
 *   S-box          : C 5 6 B 9 0 A D 3 E F 8 4 7 1 2
 *   inverse S-box  : 5 E F 8 C 1 2 D B 4 6 3 0 7 9 A
 * The key schedule uses the "delta" tables x ^ S[x] and x ^ inverse S[x]:
 * XORing the delta into the key register replaces x by S[x] in place.
 * The inverse S-box itself is used once, in the nibble loop in main. */
#define BOX4(a, b, c, d)  ((((uint32_t)(a)) | ((uint32_t)(b) << 4) | \
                            ((uint32_t)(c) << 8) | ((uint32_t)(d) << 12)) << 12)
#define BOX_SELECT(x, w0, w1, w2, w3) \
        (((x) & 8u) ? (((x) & 4u) ? (w3) : (w2)) : (((x) & 4u) ? (w1) : (w0)))
#define SBOX_DELTA_AT_12(x) \
        (BOX_SELECT(x, BOX4(0xC,0x4,0x4,0x8), BOX4(0xD,0x5,0xC,0xA), BOX4(0xB,0x7,0x5,0x3), BOX4(0x8,0xA,0xF,0xD)) >> (((x) & 3u) << 2))
#define INV_SBOX_DELTA_AT_12(x) \
        (BOX_SELECT(x, BOX4(0x5,0xF,0xD,0xB), BOX4(0x8,0x4,0x4,0xA), BOX4(0x3,0xD,0xC,0x8), BOX4(0xC,0xA,0x7,0x5)) >> (((x) & 3u) << 2))

/* ---------------- Arena ----------------
 * The arena's only cycles lie on three corridors between N5 and N14:
 *   slots 0..3  :  5  7 15 14                                (weight  27)
 *   slots 4..7  :  5  1  4 14                                (weight  35)
 *   slots 8..19 :  5  8 20 27 29 32 28 31 35 30 13 14        (weight 131)
 * Every other node hangs in a tree below one corridor node.
 *
 * Location word of a node - always a multiple of 4096, i.e. a single lui:
 *   TREE(p)         : bit 31 set (a sign test); parent node p in bits 21..16
 *   CORE(slot,cost) : bit 31 clear;
 *                     bits 29..21 : BIAS = 131 + (weight to N5) - (weight to N14),
 *                                   measured along the node's own corridor
 *                     bits 20..16 : slot
 *                     bits 15..12 : length code c of the corridor
 *                                   (corridor weight = 27 + 8c; c = 0, 1, 13)
 *   cost is the weight from N5 along the corridor, so
 *   BIAS = 131 + 2 cost - (27 + 8c). It is 131 when both junctions are
 *   equally far, larger when N14 is nearer.
 */
#define HUB_WEIGHT 27u
#define BIAS_ZERO  131u
#define LENGTH_CODE(slot) ((slot) < 4u ? 0u : ((slot) < 8u ? 1u : 13u))
#define CORE(slot, cost)  ((((BIAS_ZERO + ((cost) << 1) - HUB_WEIGHT - (LENGTH_CODE(slot) << 3)) << 9) | \
                            ((uint32_t)(slot) << 4) | LENGTH_CODE(slot)) << 12)
#define TREE(parent)      (0x80000000u | ((uint32_t)(parent) << 16))
#define IS_TREE(w)        ((int32_t)(w) < 0)
#define PARENT_OF(w)      (((w) >> 16) & 63u)
#define SLOT_OF(w)        (((w) >> 16) & 31u)
#define BIAS_OF(w)        (((w) >> 21) & 511u)
#define CODE_OF(w)        (((w) >> 12) & 15u)
/* first / last slot of the corridor of a core word: 0, 4, 8 / 3, 7, 19 */
#define FIRST_SLOT(w)     ((((w) >> 10) & 4u) + (((w) >> 13) & 4u))
#define LAST_SLOT(first)  ((first) == 8u ? 19u : (first) + 3u)
/* location word of node n (1..36); the entry for the unused index 0 is 0 */
#define LOCATION(n) \
    (((n) & 32u) ? PICK8(n, CORE(13,49), TREE(30), TREE(31), CORE(16,88),                  /* N32..35 */ \
                            TREE(1), 0u, 0u, 0u) :                                         /* N36     */ \
     ((n) & 16u) ? (((n) & 8u) \
        ? PICK8(n, TREE(27), TREE(23), TREE(29), CORE(11,33),                              /* N24..27 */ \
                   CORE(14,64), CORE(12,44), CORE(17,107), CORE(15,69))                    /* N28..31 */ \
        : PICK8(n, TREE(23), TREE(16), TREE(19), TREE(11),                                 /* N16..19 */ \
                   CORE(10,22), TREE(20), TREE(25), TREE(26)))                             /* N20..23 */ \
                 : (((n) & 8u) \
        ? PICK8(n, CORE(9,11), TREE(11), TREE(7), TREE(8),                                 /* N8..11  */ \
                   TREE(9), CORE(18,126), CORE(3,27), CORE(2,22))                          /* N12..15 */ \
        : PICK8(n, 0u, CORE(5,5), TREE(4), TREE(6),                                        /* N1..3   */ \
                   CORE(6,20), CORE(0,0), TREE(1), CORE(1,11))))                           /* N4..7   */
/* the node at a corridor slot: two nodes per constant, again one lui each */
#define TWO(a, b)         ((((uint32_t)(a)) | ((uint32_t)(b) << 6)) << 12)
#define SLOT_PAIR(q) \
    (((q) & 8u) ? PICK2(q, TWO(35,30), TWO(13,14)) \
                : PICK8(q, TWO(5,7),  TWO(15,14), TWO(5,1),   TWO(4,14), \
                           TWO(5,8),  TWO(20,27), TWO(29,32), TWO(28,31)))
/* one move along a corridor, as a pair of 5-bit slots */
#define SEGMENT(from, to) ((from) | ((to) << 5))
/* the number of path nodes written so far is kept in bits 12..9 of lo */
#define LENGTH            ((lo >> 9) & 15u)
#define LENGTH_ONE        (1u << 9)

// ##############################################

// main function
int main(int argc, char const *argv[]) {

    #ifdef __linux__

        if (argc < 4) {
            _put_str("usage: ./Path_Planner_Dec <current_node> <next_node> <is_encrypted>\n");
            _put_str("       current_node     : where the bot is, e.g. 35 (the start box)\n");
            _put_str("       is_encrypted = 0 : next_node is a node number, e.g. 7\n");
            _put_str("       is_encrypted = 1 : next_node is the encrypted code, 16 hex digits\n");
            return 1;
        }
        uint8_t  CURRENT_NODE        = atoi(argv[1]);
        uint8_t  IS_ENCRYPTED        = atoi(argv[3]);
        uint8_t  NEXT_NODE           = 0;
        uint32_t ENCRYPTED_HI        = 0;
        uint32_t ENCRYPTED_LO        = 0;
        if (IS_ENCRYPTED) {
            if (!read_block(argv[2], &ENCRYPTED_HI, &ENCRYPTED_LO)) {
                _put_str("with is_encrypted = 1, next_node must be exactly 16 hex digits\n");
                return 1;
            }
        }
        else {
            NEXT_NODE = atoi(argv[2]);
        }
        uint8_t MESSAGE_0           = 0;
        uint8_t MESSAGE_1           = 0;
        uint8_t MESSAGE_2           = 0;
        uint8_t MESSAGE_3           = 0;
        uint8_t MESSAGE_4           = 0;
        uint8_t NODE_POINT          = 0;
        uint8_t CPU_DONE            = 0;

    #else
        // Address value of variables are updated for RISC-V Implementation
        // inputs: 0x02000000 .. 0x0200000F
        #define ENCRYPTED_HI        (* (volatile uint32_t * ) 0x02000000)
        #define ENCRYPTED_LO        (* (volatile uint32_t * ) 0x02000004)
        #define IS_ENCRYPTED        (* (volatile uint8_t  * ) 0x02000008)
        #define NEXT_NODE           (* (volatile uint8_t  * ) 0x0200000c)
        #define CURRENT_NODE        (* (volatile uint8_t  * ) 0x0200000d)
        // outputs: 0x02000010 .. 0x0200001F
        #define MESSAGE_0           (* (volatile uint8_t  * ) 0x02000010)
        #define MESSAGE_1           (* (volatile uint8_t  * ) 0x02000011)
        #define MESSAGE_2           (* (volatile uint8_t  * ) 0x02000012)
        #define MESSAGE_3           (* (volatile uint8_t  * ) 0x02000013)
        #define MESSAGE_4           (* (volatile uint8_t  * ) 0x02000014)
        #define NODE_POINT          (* (volatile uint8_t  * ) 0x02000018)
        #define CPU_DONE            (* (volatile uint8_t  * ) 0x0200001c)

    #endif

    // read once here: for the next run, the program may write IS_ENCRYPTED = 0
    uint8_t is_encrypted = IS_ENCRYPTED;

    // the message: bytes 1..5 of the decrypted block (0x00 = no character)
    uint8_t message[5] = { 0, 0, 0, 0, 0 };

    // array to store the planned path
    uint8_t path_planned[40];
    // index to keep track of the path_planned array
    uint8_t idx = 0;

    uint8_t start_point = CURRENT_NODE;   // where the bot is
    uint8_t end_point   = 0;              // where the bot goes

    // ############# Add your code here #############

    /* ---------- 1. PRESENT-80 decryption ----------
     * The 80-bit key register is kh (bits 79..48), km (bits 47..16) and the
     * top half of kl (bits 15..0).
     *
     * One step of the key schedule is "rotate left by 61, S-box bits 79..76,
     * XOR the round counter into bits 19..15". The same step, written with
     * the rotation last, is "S-box bits 18..15, XOR the counter into bits
     * 38..34, rotate left by 61". Those bits are the low bits of km and the
     * top bit of kl, so they are reached with small constants only.
     *
     * Run the schedule forward to K32, then undo one round at a time,
     * rewinding the key register as we go. */
    uint32_t hi = 0, lo = 0;
    unsigned node;
    (void)start_point;          /* not used: CURRENT_NODE is read again further down, */
    (void)end_point;            /* and the end of the move is kept in lo             */
    if (is_encrypted) {
        uint32_t kh = PRESENT_KEY_HI, km = PRESENT_KEY_MID;
        uint32_t kl = (uint32_t)PRESENT_KEY_LO << 16;
        for (unsigned i = 1u; i != 32u; ++i) {
            unsigned x = ((km & 7u) << 1) | (kl >> 31);         /* key bits 18..15 */
            x = (SBOX_DELTA_AT_12(x) >> 12) & 15u;              /* x ^ S[x] */
            km ^= (x >> 1) ^ (i << 18);
            kl ^= x << 31;
            /* rotate left by 61 = rotate right by 19 */
            uint32_t t = (kh >> 19) | ((kl >> 16) << 13) | (km << 29);
            kl = (km >> 3) << 16;
            km = (kh << 13) | (km >> 19);
            kh = t;
        }
        hi = ENCRYPTED_HI ^ kh;
        lo = ENCRYPTED_LO ^ km;
        /* 31 rounds of 16 nibbles each. The counters share a register with
         * the key: kl bits 9..5 hold the round (31 down to 1) and bits 4..0
         * the nibbles left in it (16 down to 0). Every test below is against
         * zero or a small constant, so no register is spent on a constant. */
        kl |= (31u << 5) | 16u;
        uint32_t plain_hi = 0, plain_lo = 0;
        do {
            /* Undo the permutation and the S-box for one nibble. Nibble n of
             * the earlier state is in bits n, n+16, n+32, n+48 of this one:
             * the two bits from hi pick the constant, the two from lo the
             * entry in it. The result is shifted in at the top of plain_hi,
             * which therefore collects eight nibbles at a time. */
            uint32_t box = (hi & 0x10000u)
                         ? ((hi & 1u) ? BOX4(0x0,0x7,0x9,0xA) : BOX4(0xB,0x4,0x6,0x3))
                         : ((hi & 1u) ? BOX4(0xC,0x1,0x2,0xD) : BOX4(0x5,0xE,0xF,0x8));
            box >>= ((lo & 1u) << 2) | ((lo >> 13) & 8u);
            plain_hi = (plain_hi >> 4) | ((box >> 12) << 28);
            lo >>= 1;
            hi >>= 1;
            --kl;
            if ((kl & 7u) == 0u) {
                if ((kl & 8u) != 0u) {
                    plain_lo = plain_hi;        /* nibbles 0..7 are complete */
                } else {
                    /* end of a round: rewind the key register by one step
                     * (rotate left by 19, undo the counter, undo the S-box)
                     * and XOR the round key */
                    uint32_t t = (kh << 19) | (km >> 13);
                    km = (km << 19) | ((kl >> 16) << 3) | (kh >> 29);
                    kl = ((kh >> 13) << 16) | (kl & 1023u);
                    kh = t;
                    km ^= (kl << 22) >> 9;                      /* round << 18 (bits 4..0 are 0) */
                    unsigned x = ((km & 7u) << 1) | (kl >> 31);
                    x = (INV_SBOX_DELTA_AT_12(x) >> 12) & 15u;  /* x ^ inverse S[x] */
                    km ^= x >> 1;
                    kl ^= x << 31;
                    hi = plain_hi ^ kh;
                    lo = plain_lo ^ km;
                    kl -= 16u;                  /* next round, 16 nibbles */
                }
            }
        } while ((kl & (31u << 5)) != 0u);
        /* hi:lo is now the decrypted code, byte 0 on top of hi */

        /* ---------- 2. Inputs for the next move (Table 4) ---------- */
        node = CURRENT_NODE;                    /* this move still starts here */
        if ((hi >> 24) == 0u) {                 /* done flag 0 */
            CURRENT_NODE = (uint8_t)lo;         /* byte 7: drop node */
            NEXT_NODE = (uint8_t)(lo >> 8);     /* byte 6: next pick-up node */
            IS_ENCRYPTED = 0;
        }
        lo = ((lo >> 16) << 16) | (lo & 255u) | 256u;
    } else {
        node = CURRENT_NODE;
        lo = NEXT_NODE;
    }

    /* ---------- 3. Shortest path, written straight into path_planned[] ----------
     * From here on everything about this move is kept in hi and lo:
     *   lo bits 7..0   : the node the path ends at
     *   lo bit  8      : 1 for a move with an encrypted code
     *   lo bits 12..9  : LENGTH, the number of nodes in path_planned[] so far
     *   lo bits 31..16 : message bytes 4 and 5;  hi bits 23..0 : bytes 1..3
     *
     * Climb from the start to its corridor node, writing the path. Climb
     * from the goal the same way, keeping its (at most four) tree nodes in
     * one register, six bits each. Then join the two corridor nodes. */
    {
        uint32_t from = 0;      /* start's corridor word; 0 while still climbing from the start */
        uint32_t suffix = 0;
        uint32_t word = 0;
        if (node - 1u < 36u && (lo & 255u) - 1u < 36u) {
            for (;;) {
                if (from) {
                    /* goal side: a node already on the path ends the move there */
                    unsigned j = 0;
                    while (j != LENGTH && path_planned[j] != node) ++j;
                    if (j != LENGTH) { lo -= (LENGTH - j - 1u) << 9; word = 0; break; }
                } else {
                    path_planned[LENGTH] = (uint8_t)node;
                    lo += LENGTH_ONE;
                }
                word = LOCATION(node);
                if (IS_TREE(word)) {                    /* go to the parent */
                    if (from) suffix = (suffix << 6) | node;
                    node = PARENT_OF(word);
                } else if (!from) {                     /* start's corridor node */
                    from = word | 1u;                   /* bit 0 only marks "set" */
                    node = lo & 255u;
                } else {
                    word |= 1u;                         /* goal's corridor node: mark "found" */
                    break;
                }
            }
        }
        uint32_t segments = 0;
        if (word) {
            /* Corridor nodes from -> word. Leave each corridor at N5 or at
             * N14; if the two ends differ, cross on the weight-27 corridor.
             * way bit 0: the start's corridor is left at N14
             *     bit 1: the goal's corridor is entered at N14
             *     bit 2: same corridor, walk straight along it */
            unsigned way;
            {
                /* a, b: BIAS of the two nodes (131 = both junctions equally
                 * far, more = N14 nearer). Crossing costs 27, so a goal with
                 * b > 131 + 27 is always entered from N14 and one with
                 * b < 131 - 27 always from N5. */
                unsigned a = BIAS_OF(from), b = BIAS_OF(word);
                unsigned d = a > b ? a - b : b - a;
                if (CODE_OF(from) == CODE_OF(word) &&
                    d <= (HUB_WEIGHT << 1) + (CODE_OF(word) << 3)) {
                    way = 4u;           /* going round through both junctions is not shorter */
                } else if (b > BIAS_ZERO + HUB_WEIGHT) {
                    way = (a <= BIAS_ZERO - HUB_WEIGHT) ? 2u : 3u;
                } else if (b < BIAS_ZERO - HUB_WEIGHT) {
                    way = (a <= BIAS_ZERO + HUB_WEIGHT) ? 0u : 1u;
                } else {
                    way = (a + b <= (BIAS_ZERO << 1)) ? 0u : 3u;  /* no crossing */
                }
            }
            if (way & 4u) {
                segments = SEGMENT(SLOT_OF(from), SLOT_OF(word));
            } else {
                unsigned slot = FIRST_SLOT(word);
                if (way & 2u) slot = LAST_SLOT(slot);
                segments = SEGMENT(slot, SLOT_OF(word));
                if (way == 2u) segments = (segments << 10) | SEGMENT(0u, 3u);
                if (way == 1u) segments = (segments << 10) | SEGMENT(3u, 0u);
                slot = FIRST_SLOT(from);
                if (way & 1u) slot = LAST_SLOT(slot);
                segments = (segments << 10) | SEGMENT(SLOT_OF(from), slot);
            }
        }
        /* walk the segments slot by slot */
        while (segments != 0u) {
            unsigned p = segments & 31u;
            unsigned end = (segments >> 5) & 31u;
            while (p != end) {
                if (p < end) ++p; else --p;
                uint32_t two = SLOT_PAIR(p >> 1);
                if (p & 1u) two >>= 6;
                path_planned[LENGTH] = (uint8_t)((two >> 12) & 63u);
                lo += LENGTH_ONE;
            }
            segments >>= 10;
        }
        /* the goal's own tree nodes, nearest the corridor first */
        while (suffix != 0u) {
            path_planned[LENGTH] = (uint8_t)(suffix & 63u);
            lo += LENGTH_ONE;
            suffix >>= 6;
        }
    }
    idx = (uint8_t)LENGTH;

    /* ---------- 4. Message ----------
     * is_encrypted is rebuilt from the bit kept in lo. Its value is the same
     * as before for every test the boilerplate makes (zero or not); writing
     * it here only tells the compiler that it need not keep the old copy in
     * a register through the loops above. */
    is_encrypted = (uint8_t)((lo >> 8) & 1u);
    if (is_encrypted) {
        message[0] = (uint8_t)(hi >> 16);
        message[1] = (uint8_t)(hi >> 8);
        message[2] = (uint8_t)hi;
        message[3] = (uint8_t)(lo >> 24);
        message[4] = (uint8_t)(lo >> 16);
    }

    // ##############################################

    // the message bytes are written into data memory (encrypted block only).
    if (is_encrypted) {
        MESSAGE_0 = message[0];
        MESSAGE_1 = message[1];
        MESSAGE_2 = message[2];
        MESSAGE_3 = message[3];
        MESSAGE_4 = message[4];
    }
    // the node values are written into data memory sequentially.
    for (int i = 0; i < idx; ++i) {
        NODE_POINT = path_planned[i];
    }
    // Path Planning Computation Done Flag
    CPU_DONE = 1;

    #ifdef __linux__    // for host pc: the output test.sh reads (see "Output (PC)" at the top)

        if (is_encrypted) {
            _put_str("Message : ");
            for (int i = 0; i < 5; ++i) {
                if (message[i]) _put_byte(message[i]);
            }
            _put_byte('\n');
        }
        for (int i = 0; i < idx; ++i) {
            _put_value(path_planned[i]);
        }
        if (is_encrypted) {
            if (IS_ENCRYPTED == 0) {            // the inputs written for the next run
                _put_str("Next current_node : ");
                _put_value(CURRENT_NODE);
                _put_str("Next next_node : ");
                _put_value(NEXT_NODE);
            }
            else {
                _put_str("Done\n");
            }
        }

    #endif

    return 0;
}
