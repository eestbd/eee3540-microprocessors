#include "address_translation.h"
#include "garbage_collection.h"
#include "nand_command.h"

void read_page(uint lpa, char* contents)
{
    const auto& data = ftl->Blk_Table[lpa / PAGE_PER_BLOCK];
    const uint offset = lpa % PAGE_PER_BLOCK;
    if (data.log_block_address >= 0) {
        const auto& log = ftl_log->Blk_Table[data.log_block_address];
        if (log.latest[offset] >= 0) {
            NAND_Command(NAND_READ, log.pba, log.latest[offset], contents);
            return;
        }
    }
    if (data.written[offset]) {
        NAND_Command(NAND_READ, data.pba, offset, contents);
    } else {
        // Return the erased value even when the backing file is sparse.
        memset(contents, '0', SECTOR_PER_PAGE);
    }
}

void write_page(uint lpa, uint sector_offset, uint sectors, char* contents)
{
    const uint lba = lpa / PAGE_PER_BLOCK;
    const uint offset = lpa % PAGE_PER_BLOCK;
    auto& data = ftl->Blk_Table[lba];
    data.last_write = ++ftl->page_writes;

    char page[SECTOR_PER_PAGE];
    if (sectors != SECTOR_PER_PAGE) {
        read_page(lpa, page);
        memcpy(page + sector_offset, contents, sectors);
        contents = page;
    }

    int slot = data.log_block_address;
    const bool in_log = slot >= 0 && ftl_log->Blk_Table[slot].latest[offset] >= 0;
    if (offset >= data.top_page && !in_log) {
        NAND_Command(NAND_PROGRAM, data.pba, offset, contents);
        data.written[offset] = true;
        ++data.written_count;
        data.top_page = offset + 1;
        return;
    }

    if (slot >= 0 && ftl_log->Blk_Table[slot].top_page == PAGE_PER_BLOCK &&
        !compact_full_log(slot)) {
        GarbageCollection(slot);
        slot = -1;
    }
    if (slot < 0) {
        slot = allocate_log_block(lba);
    }

    auto& log = ftl_log->Blk_Table[slot];
    const uint next = log.top_page;
    NAND_Command(NAND_PROGRAM, log.pba, next, contents);
    if (log.latest[offset] < 0 && !data.written[offset]) {
        ++log.added_pages;
    }
    log.latest[offset] = next;
    log.sequential_prefix = log.sequential_prefix && offset == next;
    ++log.top_page;

    if (log.top_page == PAGE_PER_BLOCK && log.sequential_prefix) {
        GarbageCollection(slot);
    }
}
