#include "ftl.h"
#include "address_translation.h"
#include "garbage_collection.h"

#include <algorithm>

void FTL_Write(uint LSA, int length, char* data)
{
    constexpr int block_sectors = PAGE_PER_BLOCK * SECTOR_PER_PAGE;
    while (length > 0) {
        if (LSA % block_sectors == 0 && length >= block_sectors) {
            overwrite_block((LSA / block_sectors) % MAX_LBA, data);
            LSA += block_sectors;
            length -= block_sectors;
            data += block_sectors;
            continue;
        }
        const uint offset = LSA % SECTOR_PER_PAGE;
        const int sectors = std::min(length, SECTOR_PER_PAGE - static_cast<int>(offset));
        write_page((LSA / SECTOR_PER_PAGE) % MAX_LPA, offset, sectors, data);
        LSA += sectors;
        length -= sectors;
        data += sectors;
    }
}

void FTL_Read(uint LSA, int length, char* data)
{
    while (length > 0) {
        const uint offset = LSA % SECTOR_PER_PAGE;
        const int sectors = std::min(length, SECTOR_PER_PAGE - static_cast<int>(offset));
        char page[SECTOR_PER_PAGE];
        read_page((LSA / SECTOR_PER_PAGE) % MAX_LPA, page);
        memcpy(data, page + offset, sectors);
        LSA += sectors;
        length -= sectors;
        data += sectors;
    }
    *data = '\0';
}

void FTL_Run(uint LSA, uint length, uint r_w, char* data)
{
    if (r_w) {
        FTL_Read(LSA, length, data);
    } else {
        FTL_Write(LSA, length, data);
    }
}
