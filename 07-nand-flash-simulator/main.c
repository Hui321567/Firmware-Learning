#include<stdint.h>
#include<stdio.h>
#include<string.h>

#define PAGE_SIZE 256U
#define PAGES_PER_BLOCK 4U
#define BLOCK_COUNT 2U
#define TOTAL_PAGES (BLOCK_COUNT*PAGES_PER_BLOCK)

#define LPN_COUNT 4U
#define INVALID_PPN UINT32_MAX

typedef struct {
    uint8_t data[PAGE_SIZE];

}NandPage;

typedef struct{
    NandPage pages[PAGES_PER_BLOCK];

}NandBlock;

typedef struct{
    NandBlock blocks[BLOCK_COUNT];

}NandFlash;

typedef enum{
    PAGE_FREE,
    PAGE_VALID,
    PAGE_INVALID
}PageState;

static NandFlash nand_flash;
static uint32_t l2p_table[LPN_COUNT];
static uint32_t next_free_ppn;
static PageState page_state[TOTAL_PAGES];

static void nand_init(void){
    for(uint32_t block = 0U ; block < BLOCK_COUNT ; block++){
        for(uint32_t page = 0U ; page < PAGES_PER_BLOCK ; page++){
            for(uint32_t data = 0U ; data < PAGE_SIZE ; data++){
                nand_flash.blocks[block].pages[page].data[data] = 0xFFU;
            }
        }
    }
}

static uint32_t nand_count_non_erased(void){
    uint32_t mismatch_count = 0U;
    for(uint32_t block = 0U ; block < BLOCK_COUNT ; block++){
        for(uint32_t page = 0U ; page < PAGES_PER_BLOCK ; page++){
            for(uint32_t data = 0U ; data < PAGE_SIZE ; data++){
                if(nand_flash.blocks[block].pages[page].data[data] != 0xFFU)
                    mismatch_count ++;
            }
        }
    }
    return mismatch_count;
}

static int nand_read(uint32_t ppn, uint8_t* buffer){
    if(ppn >= TOTAL_PAGES)return -1;
    if(buffer == NULL)return -2;

    uint32_t block = ppn / PAGES_PER_BLOCK;
    uint32_t page = ppn % PAGES_PER_BLOCK;

    for(uint32_t i = 0U ; i < PAGE_SIZE ; i++){
        buffer[i] = nand_flash.blocks[block].pages[page].data[i];
    }
    return 0;
}

static int nand_program(uint32_t ppn, const uint8_t* buffer){
    if(ppn >= TOTAL_PAGES)return -1;
    if(buffer == NULL)return -2;

    uint32_t block = ppn/PAGES_PER_BLOCK;
    uint32_t page = ppn%PAGES_PER_BLOCK;

    for(uint32_t i = 0U ; i < PAGE_SIZE ; i++){
        uint8_t old_data = nand_flash.blocks[block].pages[page].data[i];
        if((old_data & buffer[i]) != buffer[i])return -3;
    }

    for(uint32_t i = 0U ; i < PAGE_SIZE ; i++){
        nand_flash.blocks[block].pages[page].data[i] &= buffer[i];
    }

    return 0;
}

static int nand_erase(uint32_t block){
    if(block >= BLOCK_COUNT)return -1;

    for(uint32_t page = 0U ; page < PAGES_PER_BLOCK ; page++){
        for(uint32_t data = 0U ; data < PAGE_SIZE ; data++){
            nand_flash.blocks[block].pages[page].data[data] = 0xFFU;
        }
    }
    return 0;
}

static void ftl_init(void){
    for(uint32_t i = 0U ; i < LPN_COUNT ; i++){
        l2p_table[i] = INVALID_PPN;
    }
    next_free_ppn = 0U;

    for(uint32_t ppn = 0U ; ppn < TOTAL_PAGES ; ppn++){
        page_state[ppn] = PAGE_FREE;
    }
}

static int ftl_find_free_ppn(void){
    for(uint32_t offset = 0U ; offset < TOTAL_PAGES ; offset++){

        uint32_t ppn = (next_free_ppn + offset) % TOTAL_PAGES;
        if(page_state[ppn] == PAGE_FREE)
            return (int)ppn;
    }

    return -1;
}

static int ftl_write(uint32_t lpn, const uint8_t* buffer){

    if(lpn >= LPN_COUNT)return -1;
    if(buffer == NULL)return -2;

    int result = ftl_find_free_ppn();
    if(result < 0) return -3;

    uint32_t old_ppn = l2p_table[lpn];
    uint32_t new_ppn = (uint32_t)result;

    if(nand_program(new_ppn, buffer) != 0)
        return -4;

    if( old_ppn != INVALID_PPN)
        page_state[old_ppn] = PAGE_INVALID;

    l2p_table[lpn] = new_ppn;
    page_state[new_ppn] = PAGE_VALID;

    next_free_ppn = (new_ppn + 1U) % TOTAL_PAGES;

    return 0;
}

static int ftl_read(uint32_t lpn, uint8_t* buffer){
    if(lpn >= LPN_COUNT)return -1;
    if(buffer == NULL)return -2;
    if(l2p_table[lpn] == INVALID_PPN)return -3;

    return nand_read(l2p_table[lpn], buffer);
}

static int ftl_find_lpn_by_ppn(uint32_t ppn){

    if(ppn >= TOTAL_PAGES) return -1;

    for(uint32_t lpn = 0U ; lpn < LPN_COUNT ; lpn++){
        if(l2p_table[lpn] == ppn) return (int)lpn;
    }
    return -1;
}

static int ftl_migrate_page(uint32_t old_ppn, uint32_t new_ppn){

    if((old_ppn >= TOTAL_PAGES) || (new_ppn >= TOTAL_PAGES)) return -1;
    if(old_ppn / PAGES_PER_BLOCK == new_ppn / PAGES_PER_BLOCK) return -1;
    if(page_state[old_ppn] != PAGE_VALID || page_state[new_ppn] != PAGE_FREE) return -1;

    int result = ftl_find_lpn_by_ppn(old_ppn);

    if(result == -1) return -1;
    uint32_t lpn = (uint32_t)result;

    uint8_t buffer[PAGE_SIZE];
    if(nand_read(old_ppn, buffer) != 0) return -1;
    if(nand_program(new_ppn, buffer) != 0) return -1;

    l2p_table[lpn] = new_ppn;
    page_state[old_ppn] = PAGE_INVALID;
    page_state[new_ppn] = PAGE_VALID;

    return 0;
}

static int ftl_reclaim_block(uint32_t block){

    if(block >= BLOCK_COUNT) return -1;

    uint32_t ppn_in_block = block * PAGES_PER_BLOCK;
    uint32_t max_ppn_in_block = ppn_in_block + PAGES_PER_BLOCK;

    for( ; ppn_in_block < max_ppn_in_block ; ppn_in_block ++){
        if(page_state[ppn_in_block] == PAGE_VALID) return -2;
    }

    if(nand_erase(block) != 0) return -3;

    ppn_in_block = block * PAGES_PER_BLOCK;

    for( ; ppn_in_block < max_ppn_in_block ; ppn_in_block ++){
        page_state[ppn_in_block] = PAGE_FREE;
    }

    return 0;
}

static int ftl_find_gc_victim_block(void){
    for(uint32_t block = 0U ; block < BLOCK_COUNT ; block++){
        uint32_t invalid_page = 0U;
        uint32_t valid_page = 0U;
        uint32_t free_outside_page = 0U;

        for(uint32_t ppn = 0U ; ppn  < TOTAL_PAGES ; ppn++){
            if((ppn/PAGES_PER_BLOCK) == block ){
                if(page_state[ppn] == PAGE_INVALID) invalid_page++;
                if(page_state[ppn] == PAGE_VALID) valid_page++;
            }
            else{
                if(page_state[ppn] == PAGE_FREE) free_outside_page++;
            }
        }

        if((invalid_page > 0U) && (valid_page <= free_outside_page)){
            return (int)block;
        }
    }
    return -1;
}

static int ftl_gc_block(void){

    int victim_block_result = ftl_find_gc_victim_block();

    if(victim_block_result < 0) return -1;

    uint32_t ppn_in_block = (uint32_t)victim_block_result * PAGES_PER_BLOCK;
    uint32_t max_ppn_in_block = ppn_in_block + PAGES_PER_BLOCK;

    for( ; ppn_in_block < max_ppn_in_block ; ppn_in_block ++){
        if(page_state[ppn_in_block] != PAGE_VALID){
            continue;
        }
        for(uint32_t ppn = 0U ; ppn < TOTAL_PAGES ; ppn ++){
            if((ppn/PAGES_PER_BLOCK != (uint32_t)victim_block_result) && (page_state[ppn] == PAGE_FREE)){

                if(ftl_migrate_page(ppn_in_block, ppn) != 0) return -1;

                break;
            }
        }
    }
    if(ftl_reclaim_block(victim_block_result) != 0) return -1;

    return 0;
}

static int test_nand_init(void){

    nand_init();

    if(nand_count_non_erased() == 0)
        return 0;
    else
        return -1;
}

static int test_ftl_init(void){
     uint32_t invalid_ppn_count = 0U;

    ftl_init();

    for(uint32_t i = 0U ; i < LPN_COUNT ; i++){
        if(l2p_table[i] == INVALID_PPN)invalid_ppn_count ++;
    }

    if(invalid_ppn_count == LPN_COUNT) 
        return 0;
    else
        return -1;
}

static int test_nand_program(void){
    uint8_t write_buffer[PAGE_SIZE];

    nand_init();

    for(uint32_t i = 0U ; i < PAGE_SIZE ; i++){
        write_buffer[i] = 0xFFU;
    }

    write_buffer[0] = 0xA5U;

    int program_result = nand_program(0U, write_buffer);

    if((program_result == 0) && (nand_count_non_erased() == 1U)){
        return 0;
    }
    else{
        return -1;
    }
}

static int test_nand_invalid_read(void){
    uint8_t read_buffer[PAGE_SIZE];

    int invalid_result = nand_read(8U, read_buffer);
    int null_result = nand_read(0U, NULL);

    if((invalid_result == -1)&&(null_result == -2)){
        return 0;
    }
    else{
        return -1;
    }
}

static int test_nand_read(void){
    uint8_t expected[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    nand_init();

    memset(expected, 0xFF, PAGE_SIZE);
    expected[0] = 0xA5U;

    if(nand_program(0U, expected) != 0)
        return -1;

    if(nand_read(0U, read_buffer) != 0)
        return -1;

    if(memcmp(read_buffer, expected, PAGE_SIZE) != 0)
        return -1;

    return 0;
}

static int test_nand_invalid_program(void){
    uint8_t read_buffer[PAGE_SIZE];
    uint8_t write_buffer[PAGE_SIZE];
    uint8_t expected[PAGE_SIZE];

    nand_init();

    memset(write_buffer, 0xFF, PAGE_SIZE);
    write_buffer[0] = 0xA5U;

    if(nand_program(0U, write_buffer) != 0)
        return -1;

    write_buffer[0] = 0xF0U;

    int invalid_program_result = nand_program(0U, write_buffer);
    if(invalid_program_result != -3) return -1;

    int verify_result = nand_read(0U, read_buffer);
    if(verify_result != 0) return -1;

    memset(expected, 0xFF, PAGE_SIZE);
    expected[0] = 0xA5U;

    if(memcmp(read_buffer, expected, PAGE_SIZE) == 0U){
        return 0;
    }
    else{
        return -1;
    }
}

static int test_block_erase(void){
    uint8_t write_buffer[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];
    uint8_t expected[PAGE_SIZE];

    nand_init();

    memset(write_buffer, 0xFF, PAGE_SIZE);
    write_buffer[0] = 0xA5U;

    for(uint32_t ppn = 0U; ppn < PAGES_PER_BLOCK; ppn++){
        if(nand_program(ppn, write_buffer) != 0)
            return -1;
    }

    if(nand_erase(0U) != 0)
        return -1;

    memset(expected, 0xFF, PAGE_SIZE);

    for(uint32_t ppn = 0U; ppn < PAGES_PER_BLOCK; ppn++){

        if(nand_read(ppn, read_buffer) != 0)
            return -1;

        if(memcmp(read_buffer, expected, PAGE_SIZE) != 0)
            return -1;
    }

    return 0;
}

static int test_other_block_preservation(void){
    uint8_t data_a[PAGE_SIZE];
    uint8_t data_b[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    nand_init();

    memset(data_a, 0xFF, PAGE_SIZE);
    memset(data_b, 0xFF, PAGE_SIZE);

    data_a[0] = 0xA5U;
    data_b[0] = 0xF0U;

    if(nand_program(0U, data_a) != 0)
        return -1;

    if(nand_program(4U, data_b) != 0)
        return -1;

    if(nand_erase(0U) != 0)
        return -1;

    if(nand_read(4U, read_buffer) != 0)
        return -1;

    if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0)
        return -1;

    return 0;
}

static int test_ftl_out_of_place(void){
    uint8_t data_a[PAGE_SIZE];
    uint8_t data_b[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    for(uint32_t i = 0U ; i < PAGE_SIZE ; i++){
        data_a[i] = 0xFFU;
        data_b[i] = 0xFFU;
    }
    data_a[0] = 0xA5U;
    data_b[0] = 0xF0U;

    nand_init();
    ftl_init();

    if(ftl_write(2U, data_a) != 0) return -1;
    if(l2p_table[2U] != 0U) return -1;
    if(ftl_read(2U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_a, PAGE_SIZE) != 0) return -1;
    if(page_state[0] != PAGE_VALID)return -1;
    if(page_state[1] != PAGE_FREE)return -1;

    if(ftl_write(2U, data_b) != 0) return -1;
    if(l2p_table[2U] != 1U) return -1;
    if(ftl_read(2U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0U) return -1;
    if(page_state[0] != PAGE_INVALID)return -1;
    if(page_state[1] != PAGE_VALID)return -1;
    if(page_state[2] != PAGE_FREE)return -1;

    if(nand_read(0U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_a, PAGE_SIZE) != 0) return -1;
    if(next_free_ppn != 2U) return -1;

    return 0;
}

static int test_ftl_no_free_page(void){
    uint8_t data[PAGE_SIZE];

    nand_init();
    ftl_init();

    if(ftl_find_gc_victim_block() != -1) return -1;

    memset(data, 0xFF, PAGE_SIZE);
    data[0] = 0xA5U;

    for(uint32_t i = 0 ; i < TOTAL_PAGES ; i++){
        if(ftl_write(2U, data) != 0) return -1;
    }

    if(ftl_write(2U, data) != -3) return -1;

    if(l2p_table[2] != 7) return -1;
    if(page_state[7] != PAGE_VALID) return -1;

    if(ftl_find_free_ppn() != -1) return -1;

    if(ftl_gc_block() != 0) return -1;

    if(ftl_find_free_ppn() == -1) return -1;

    uint8_t erase_buffer[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    memset(erase_buffer, 0xFFU, PAGE_SIZE);

    for(uint32_t ppn = 0 ; ppn < PAGES_PER_BLOCK ; ppn++){

        if(page_state[ppn] != PAGE_FREE) return -1;
        if(nand_read(ppn, read_buffer) != 0) return -1;
        if(memcmp(read_buffer, erase_buffer,PAGE_SIZE) != 0) return -1;
    }

    if(l2p_table[2U] != 7U) return -1;
    if(page_state[7U] != PAGE_VALID) return -1;
    if(ftl_read(2U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data, PAGE_SIZE) != 0) return -1;

    data[0] = 0xF0U;

    if(ftl_write(2U, data) != 0)
        return -1;

    if(l2p_table[2U] != 0U)
        return -1;

    if(page_state[0U] != PAGE_VALID)
        return -1;

    if(page_state[7U] != PAGE_INVALID)
        return -1;

    if(next_free_ppn != 1U)
        return -1;

    if(ftl_read(2U, read_buffer) != 0)
        return -1;

    if(memcmp(read_buffer, data, PAGE_SIZE) != 0)
        return -1;

    return 0;
}

static int test_ftl_migrate_page(void){

    uint8_t data[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    nand_init();
    ftl_init();

    memset(data, 0xFF, PAGE_SIZE);
    data[0] = 0xA5U;

    if(ftl_write(0U, data) != 0) return -1;
    if(ftl_write(0U, data) != 0) return -1;
    if(ftl_write(1U, data) != 0) return -1;

    if(l2p_table[1U] != 2U) return -1;

    if(ftl_migrate_page(2U, 5U) != 0) return -1;

    if(l2p_table[1U] != 5U) return -1;

    if(page_state[2U] != PAGE_INVALID) return -1;
    if(page_state[5U] != PAGE_VALID) return -1;

    if(ftl_read(1U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data, PAGE_SIZE) != 0) return -1;

    if(ftl_find_gc_victim_block() != 0) return -1;

    return 0;
}

static int test_ftl_gc_mixed_block(void){

    uint8_t data_a[PAGE_SIZE];
    uint8_t data_b[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];
    uint8_t erase_buffer[PAGE_SIZE];

    memset(data_a, 0xA5, PAGE_SIZE);
    memset(data_b, 0xF0, PAGE_SIZE);
    memset(erase_buffer, 0xFF, PAGE_SIZE);

    nand_init();
    ftl_init();

    if(ftl_write(0U, data_a) != 0) return -1;
    if(ftl_write(0U, data_a) != 0) return -1;
    if(ftl_write(1U, data_b) != 0) return -1;

    if(ftl_gc_block() != 0) return -1;

    for(uint32_t ppn = 0U ; ppn < PAGES_PER_BLOCK ; ppn++){
        if(page_state[ppn] != PAGE_FREE) return -1;

        if(nand_read(ppn, read_buffer) != 0) return -1;
        if(memcmp(read_buffer, erase_buffer, PAGE_SIZE) != 0)
            return -1;
    }

    if(l2p_table[0] != 4U) return -1;
    if(l2p_table[1] != 5U) return -1;

    if(page_state[4] != PAGE_VALID) return -1;
    if(page_state[5] != PAGE_VALID) return -1;

    if(ftl_read(0U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_a, PAGE_SIZE) != 0) return -1;

    if(ftl_read(1U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0) return -1;

    for(uint32_t i = 0U; i < 4U; i++){
        if(ftl_write(2U, data_b) != 0) return -1;
    }

    if(l2p_table[2U] != 0U) return -1;
    if(page_state[0U] != PAGE_VALID) return -1;

    if(ftl_read(2U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0) return -1;

    return 0;
}

static int test_ftl_gc_mixed_block1(void){

    uint8_t data_a[PAGE_SIZE];
    uint8_t data_b[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    nand_init();
    ftl_init();

    memset(data_a, 0xA5, PAGE_SIZE);
    memset(data_b, 0xF0, PAGE_SIZE);

    for(uint32_t i = 0U; i < 5U; i++){
        if(ftl_write(0U, data_a) != 0) return -1;
    }

    if(ftl_gc_block() != 0) return -1;

    if(ftl_write(0U, data_b) != 0) return -1;
    if(ftl_write(1U, data_a) != 0) return -1;

    if(ftl_find_gc_victim_block() != 1) return -1;

    if(ftl_gc_block() != 0) return -1;

    if(l2p_table[0U] != 0U) return -1;
    if(l2p_table[1U] != 1U) return -1;

    for(uint32_t ppn = 4U; ppn < TOTAL_PAGES; ppn++){
        if(page_state[ppn] != PAGE_FREE) return -1;
    }

    if(ftl_read(0U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0) return -1;

    if(ftl_read(1U, read_buffer) != 0) return -1;
    if(memcmp(read_buffer, data_a, PAGE_SIZE) != 0) return -1;

    return 0;
}

static int test_ftl_gc_no_victim(void){

    uint8_t data_a[PAGE_SIZE];
    uint8_t data_b[PAGE_SIZE];
    uint8_t read_buffer[PAGE_SIZE];

    nand_init();
    ftl_init();

    memset(data_a, 0xA5, PAGE_SIZE);
    memset(data_b, 0xF0, PAGE_SIZE);

    // Fill Block 0
    if(ftl_write(0U, data_a) != 0) return -1;
    if(ftl_write(1U, data_b) != 0) return -1;
    if(ftl_write(2U, data_a) != 0) return -1;
    if(ftl_write(3U, data_b) != 0) return -1;

    // Fill Block 1 and create INVALID pages
    if(ftl_write(0U, data_b) != 0) return -1;
    if(ftl_write(2U, data_b) != 0) return -1;
    if(ftl_write(0U, data_a) != 0) return -1;
    if(ftl_write(2U, data_a) != 0) return -1;

    if(ftl_find_free_ppn() != -1) return -1;

    if(ftl_find_gc_victim_block() != -1) return -1;

    if(ftl_gc_block() != -1) return -1;

    if(l2p_table[0U] != 6U) return -1;
    if(l2p_table[1U] != 1U) return -1;
    if(l2p_table[2U] != 7U) return -1;
    if(l2p_table[3U] != 3U) return -1;

    // Verify all logical data remains readable
    for(uint32_t lpn = 0U; lpn < LPN_COUNT; lpn++){

        if(ftl_read(lpn, read_buffer) != 0) return -1;

        if(lpn == 0U || lpn == 2U){
            if(memcmp(read_buffer, data_a, PAGE_SIZE) != 0)
                return -1;
        }
        else{
            if(memcmp(read_buffer, data_b, PAGE_SIZE) != 0)
                return -1;
        }
    }

    return 0;
}

int main(void){

    uint32_t failed_count = 0U;

    printf("=== NAND Flash Simulator Tests ===\n");

    nand_init();
    ftl_init();


    if(test_ftl_init() == 0){
        printf("[PASS] FTL Initailization\n");
    }
    else{
        printf("[FAIL] FTL Initailization\n");
        failed_count++;
    }

    if(test_nand_init() == 0){
        printf("[PASS] NAND Initialization\n");
    }
    else{
        printf("[FAIL] NAND Initialization\n");
        failed_count++;
    }


    if(test_nand_program() == 0){
        printf("[PASS] Page Program\n");
    }
    else{
        printf("[FAIL] Page Program\n");
        failed_count++;
    }

    if(test_nand_invalid_read() == 0){
        printf("[PASS] Invalid Read Parameters\n");
    }
    else{
        printf("[FAIL] Invalid Read Parameters\n");
        failed_count++;
    }

    if(test_nand_read() == 0U){
        printf("[PASS] Page Read (256 Bytes)\n");
    }
    else{
        printf("[FAIL] Page Read (256 Bytes)\n");
        failed_count++;
    }


   
    if( test_nand_invalid_program() == 0U){
        printf("[PASS] Invalid Program & Data Preservation\n");
    }
    else{
        printf("[FAIL] Invalid Program & Data Preservation\n");
        failed_count++;
    }


    if(test_block_erase() == 0){
        printf("[PASS] Block Erase\n");
    }
    else{
        printf("[FAIL] Block Erase\n");
        failed_count++;
    }
    


    if(test_other_block_preservation() == 0){

        printf("[PASS] Other Block Data Preservation\n");
    }
    else{
        printf("[FAIL] Other Block Data Preservation\n");
        failed_count++;
    }

    printf("====== FTL TEST ======\n");

    if(test_ftl_out_of_place() == 0){
        printf("[PASS] FTL Out-of-place Update\n");
    }
    else{
        printf("[FAIL] FTL Out-of-place Update\n");
        failed_count++;
    }

    if(test_ftl_no_free_page() == 0){
        printf("[PASS] FTL No Free Page\n");
    }
    else{
        printf("[FAIL] FTL No Free Page\n");
        failed_count++;
    }

    if(test_ftl_migrate_page() == 0){
        printf("[PASS] FTL Valid Page Migration\n");
    }
    else{
        printf("[FAIL] FTL Valid Page Migration\n");
        failed_count++;
    }

    if(test_ftl_gc_mixed_block() == 0){
        printf("[PASS] FTL Mixed Block GC\n");
    }
    else{
        printf("[FAIL] FTL Mixed Block GC\n");
        failed_count++;
    }

    if(test_ftl_gc_mixed_block1() == 0){
        printf("[PASS] FTL Block 1 GC\n");
    }
    else{
        printf("[FAIL] FTL Block 1 GC\n");
        failed_count++;
    }

    if(test_ftl_gc_no_victim() == 0){
        printf("[PASS] FTL GC No Victim\n");
    }
    else{
        printf("[FAIL] FTL GC No Victim\n");
        failed_count++;
    }

    printf("\nTests: %u passed, %u failed\n",
       (unsigned int)(14U - failed_count),
       (unsigned int)failed_count);

    return (failed_count == 0U) ? 0 : 1;
}