#include <stdint.h>
#include <stdio.h>

/*
 * C910 I-cache data_array addressing model (from public docs):
 * - line size: 64B
 * - sets: 512 (index bits [14:6])
 * - fetch packet width: 16B (128b), selected by pkt_idx=[5:4]
 * - each 16B packet = 4 x 32b words (bank lanes)
 */

static void decode_pc(uint64_t pc)
{
    unsigned set_idx = (unsigned)((pc >> 6) & 0x1ffULL);
    unsigned pkt_idx = (unsigned)((pc >> 4) & 0x3ULL);
    unsigned row_idx = (unsigned)((pc >> 4) & 0x7ffULL);
    unsigned line_off = (unsigned)(pc & 0x3fULL);
    unsigned word_in_pkt = (unsigned)((pc >> 2) & 0x3ULL);
    unsigned byte_in_word = (unsigned)(pc & 0x3ULL);
    unsigned halfword_in_pkt = (unsigned)((pc >> 1) & 0x7ULL);

    unsigned pkt_base = pkt_idx * 16U;

    printf("pc=0x%08llx set=%3u pkt=%u row=%4u line_off=%2u ",
           (unsigned long long)pc,
           set_idx,
           pkt_idx,
           row_idx,
           line_off);
    printf("packet_bytes=[%u..%u] word_lane(bank)=%u byte_in_word=%u hword_slot=%u\n",
           pkt_base,
           pkt_base + 15U,
           word_in_pkt,
           byte_in_word,
           halfword_in_pkt);
}

/*
 * 需要先把 I-cache 的 set/pkt/bank 地址切分讲清楚，后续才能：
 * 1) 精确构造冲突地址与 eviction set；
 * 2) 判断观测到的时延变化是 BTB/BHT/IBP 还是 I-cache 走向造成的混叠。
 * 这些字段确实对应前端取指路径中的访问选择信号。
 */
int main(void)
{
    uint64_t base = 0x0000000080001000ULL;

    printf("C910 I-cache data_array model walk (same cache line, offset 0..63):\n");
    printf("- pkt_idx = PC[5:4] selects one 16B packet in a 64B line\n");
    printf("- word_lane(bank) = PC[3:2] selects 32b lane inside that packet\n\n");

    for (unsigned off = 0; off < 64; off += 4)
        decode_pc(base + off);

    return 0;
}
