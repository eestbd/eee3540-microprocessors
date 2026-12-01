#include "header.h"

void initialization()
{
    ftl = static_cast<FTL_t*>(calloc(1, sizeof(FTL_t)));
    ftl_log = static_cast<FTL_log_t*>(calloc(1, sizeof(FTL_log_t)));
    if (!ftl || !ftl_log) {
        perror("allocate FTL tables");
        exit(EXIT_FAILURE);
    }

    for (uint lba = 0; lba < NUM_OF_LOGICAL_BLOCK; ++lba) {
        ftl->Blk_Table[lba].pba = lba;
        ftl->Blk_Table[lba].log_block_address = -1;
    }

    for (uint slot = 0; slot < NUM_OF_LOG_BLOCK; ++slot) {
        ftl_log->Blk_Table[slot].pba = NUM_OF_LOGICAL_BLOCK + slot;
    }

    number_of_free_block = NUM_OF_LOG_BLOCK;
    count_nand_program = 0;
    count_nand_read = 0;
    count_nand_erase = 0;
}
