#ifndef _STRUCT_H_
#define _STRUCT_H_

enum BLOCK_STATE {
    BLOCK_FREE = 0,
    BLOCK_VALID = 1,
};

enum NAND_CMD {
    NAND_PROGRAM = 1,
    NAND_READ = 2,
    NAND_ERASE = 3,
    NAND_COPY_BACK_READ = 4,
    NAND_COPY_BACK_PROGRAM = 5,
    NAND_RANDOM_DATA_INPUT = 6
};

struct data_blk_table_t {
    uint pba;
    uint top_page;
    bool written[PAGE_PER_BLOCK]; // Presence only. Physical offset equals logical offset.
    uint written_count;
    int log_block_address;       // -1 when there is no associated log.
    unsigned long long last_write;
};

struct log_blk_table_t {
    BLOCK_STATE state;
    uint pba;
    uint top_page;
    uint data_block_address;
    short latest[PAGE_PER_BLOCK]; // Logical offset -> newest log page, or -1.
    uint added_pages;             // Offsets not yet present in the data block.
    bool sequential_prefix;       // Every appended page is at its logical offset.
};

struct FTL_t {
    data_blk_table_t Blk_Table[NUM_OF_LOGICAL_BLOCK];
    unsigned long long page_writes;
};

struct FTL_log_t {
    log_blk_table_t Blk_Table[NUM_OF_LOG_BLOCK];
};

extern uint number_of_free_block;
extern uint count_nand_program;
extern uint count_nand_read;
extern uint count_nand_erase;

#endif
