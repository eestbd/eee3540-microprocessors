#include "garbage_collection.h"
#include "ftl.h"
#include "nand_command.h"

#include <algorithm>
#include <cassert>
#include <cmath>

#if defined(IDEA_POLICY) && IDEA_POLICY == 3
// Defaults selected on validation writes 3271–4360.
#ifndef IDEA_MARGIN
#define IDEA_MARGIN 0.5
#endif
#ifndef IDEA_MAX_WEAR_GAP
#define IDEA_MAX_WEAR_GAP 1
#endif
#endif

namespace {

constexpr uint max_compaction_pages = 5 * PAGE_PER_BLOCK / 8;

constexpr int gc_wear_weight = 48;
constexpr int static_wear_gap = 3;
constexpr unsigned long long cold_age = MAX_LPA; // In processed host page writes.

enum class WearOrder { Least, Most };

int find_free_slot(WearOrder order)
{
    int best = -1;
    for (int slot = 0; slot < NUM_OF_LOG_BLOCK; ++slot) {
        const auto& block = ftl_log->Blk_Table[slot];
        if (block.state != BLOCK_FREE) {
            continue;
        }
        if (best < 0) {
            best = slot;
            continue;
        }
        const int wear = erase_counter[block.pba];
        const int best_wear = erase_counter[ftl_log->Blk_Table[best].pba];
        if ((order == WearOrder::Least && wear < best_wear) ||
            (order == WearOrder::Most && wear > best_wear)) {
            best = slot;
        }
    }
    assert(best >= 0);
    return best;
}

int choose_heat_slot(int least, MergeHeat heat)
{
    if (heat != MergeHeat::Cold) {
        return least;
    }

    const int most = find_free_slot(WearOrder::Most);
    if (erase_counter[ftl_log->Blk_Table[most].pba] == erase_counter[ftl_log->Blk_Table[least].pba]) {
        return least;
    }
    return most;
}

int choose_full_merge_slot(uint lba)
{
    const int least = find_free_slot(WearOrder::Least);
#if defined(IDEA_POLICY) && IDEA_POLICY == 3
    constexpr double margin = IDEA_MARGIN;
    constexpr int max_wear_gap = IDEA_MAX_WEAR_GAP;
    static_assert(margin >= 0 && max_wear_gap >= 0, "Placement limits cannot be negative");

    double score;
    const auto heat = full_merge_heat(lba, &score);
    const int proposed = choose_heat_slot(least, heat);
    if (proposed == least || heat == MergeHeat::Unknown || !std::isfinite(score) ||
        std::abs(score - full_merge_hot_threshold) < margin) {
        return least;
    }

    const int wear_gap = std::abs(erase_counter[ftl_log->Blk_Table[proposed].pba] -
                                  erase_counter[ftl_log->Blk_Table[least].pba]);
    return wear_gap <= max_wear_gap ? proposed : least;
#else
    return choose_heat_slot(least, full_merge_heat(lba));
#endif
}

struct ReclaimCost {
    int copies;
    int erases;
    int wear;
};

ReclaimCost reclaim_cost(const log_blk_table_t& log)
{
    const auto& data = ftl->Blk_Table[log.data_block_address];
    const int data_wear = erase_counter[data.pba];
    if (log.sequential_prefix) {
        int copies = 0;
        for (uint offset = log.top_page; offset < data.top_page; ++offset) {
            copies += data.written[offset];
        }
        return {copies, 1, data_wear};
    }
    return {static_cast<int>(data.written_count + log.added_pages), 2,
            data_wear + erase_counter[log.pba]};
}

int select_victim()
{
    int best = -1;
    long long best_score = 0;
    for (int slot = 0; slot < NUM_OF_LOG_BLOCK; ++slot) {
        const auto& log = ftl_log->Blk_Table[slot];
        if (log.state != BLOCK_VALID) {
            continue;
        }
        const ReclaimCost cost = reclaim_cost(log);
        // Scaled change in the sum of squared deviations after the proposed erases.
        const long long wear_cost =
            (2LL * cost.wear + cost.erases) * NUM_OF_TOTAL_BLOCK
            - 2LL * cost.erases * count_nand_erase - cost.erases * cost.erases;
        const int work = 2 * cost.copies + 192 * cost.erases +
                         5 * (PAGE_PER_BLOCK - static_cast<int>(log.top_page));
        const long long score = work * NUM_OF_TOTAL_BLOCK + gc_wear_weight * wear_cost;
        if (best < 0 || score < best_score) {
            best = slot;
            best_score = score;
        }
    }
    assert(best >= 0);
    return best;
}

void copy_page(uint source, uint source_page, uint target, uint target_page)
{
    char contents[SECTOR_PER_PAGE];
    NAND_Command(NAND_READ, source, source_page, contents);
    NAND_Command(NAND_PROGRAM, target, target_page, contents);
}

void move_cold_data()
{
    const int slot = find_free_slot(WearOrder::Most);
    auto& target = ftl_log->Blk_Table[slot];
    const int target_wear = erase_counter[target.pba];
    const long long total_wear = count_nand_erase;
    if (1LL * target_wear * NUM_OF_TOTAL_BLOCK < total_wear) {
        return;
    }
    const int min_free_slot = find_free_slot(WearOrder::Least);
    const int min_free_wear = erase_counter[ftl_log->Blk_Table[min_free_slot].pba];

    // Exchange colder data with an already worn free block.
    data_blk_table_t* donor = nullptr;
    for (auto& data : ftl->Blk_Table) {
        const int wear = erase_counter[data.pba];
        if (data.log_block_address >= 0 || data.written_count == 0 ||
            ftl->page_writes - data.last_write < cold_age ||
            target_wear - wear < static_wear_gap || wear > min_free_wear ||
            1LL * wear * NUM_OF_TOTAL_BLOCK > total_wear) {
            continue;
        }
        if (!donor || wear < erase_counter[donor->pba] ||
            (wear == erase_counter[donor->pba] && data.last_write < donor->last_write)) {
            donor = &data;
        }
    }
    if (!donor) {
        return;
    }

    for (uint offset = 0; offset < donor->top_page; ++offset) {
        if (donor->written[offset]) {
            copy_page(donor->pba, offset, target.pba, offset);
        }
    }
    std::swap(donor->pba, target.pba);
    erase_Block(slot);
}

} // namespace

int allocate_log_block(uint lba)
{
    // Reclaim before consuming the free-block allocation reserve.
    if (number_of_free_block <= 2) {
        GarbageCollection();
    }
    const int slot = find_free_slot(WearOrder::Least);
    auto& log = ftl_log->Blk_Table[slot];
    log.state = BLOCK_VALID;
    log.data_block_address = lba;
    log.top_page = 0;
    log.added_pages = 0;
    log.sequential_prefix = true;
    std::fill_n(log.latest, PAGE_PER_BLOCK, -1);
    ftl->Blk_Table[lba].log_block_address = slot;
    --number_of_free_block;
    return slot;
}

bool compact_full_log(int slot)
{
    auto& log = ftl_log->Blk_Table[slot];
    assert(log.top_page == PAGE_PER_BLOCK);
    const auto& data = ftl->Blk_Table[log.data_block_address];
    const int log_wear = erase_counter[log.pba];
    if (log_wear > erase_counter[data.pba] + 1 ||
        1LL * (log_wear - 1) * NUM_OF_TOTAL_BLOCK > count_nand_erase) {
        return false;
    }
    const uint live = std::count_if(log.latest, log.latest + PAGE_PER_BLOCK,
                                   [](short page) { return page >= 0; });
    if (live > max_compaction_pages) {
        return false;
    }
    const int destination = find_free_slot(WearOrder::Least);
    auto& scratch = ftl_log->Blk_Table[destination];
    // Keep the live log on one freshly erased block without increasing its wear.
    if (erase_counter[scratch.pba] > log_wear) {
        return false;
    }
    uint next = 0;
    bool sequential = true;
    for (uint offset = 0; offset < PAGE_PER_BLOCK; ++offset) {
        const short old_page = log.latest[offset];
        if (old_page >= 0) {
            copy_page(log.pba, old_page, scratch.pba, next);
            log.latest[offset] = next;
            sequential = sequential && offset == next;
            ++next;
        }
    }
    // Keep the logical owner and its log slot; only the slot PBAs change.
    std::swap(log.pba, scratch.pba);
    log.top_page = next;
    log.sequential_prefix = sequential;
    erase_Block(destination);
    move_cold_data();
    return true;
}

void GarbageCollection(int selected_victim)
{
    const int victim = selected_victim < 0 ? select_victim() : selected_victim;
    auto& log = ftl_log->Blk_Table[victim];
    auto& data = ftl->Blk_Table[log.data_block_address];
    const uint added_pages = log.added_pages;

    if (log.sequential_prefix) {
        // Complete the sequential prefix in place. A complete log needs zero copies.
        for (uint offset = log.top_page; offset < data.top_page; ++offset) {
            if (data.written[offset]) {
                copy_page(data.pba, offset, log.pba, offset);
            }
        }
        std::fill_n(data.written, log.top_page, true);
        data.top_page = std::max(data.top_page, log.top_page);
        std::swap(data.pba, log.pba);
        erase_Block(victim);
    } else {
        const int destination = choose_full_merge_slot(log.data_block_address);
        auto& free = ftl_log->Blk_Table[destination];

        uint top_page = 0;
        for (uint offset = 0; offset < PAGE_PER_BLOCK; ++offset) {
            const int source = log.latest[offset];
            if (source >= 0) {
                copy_page(log.pba, source, free.pba, offset);
                data.written[offset] = true;
                top_page = offset + 1;
            } else if (data.written[offset]) {
                copy_page(data.pba, offset, free.pba, offset);
                top_page = offset + 1;
            }
        }
        data.top_page = top_page;
        std::swap(data.pba, free.pba);
        erase_Block(victim);
        erase_Block(destination);
    }

    data.written_count += added_pages;
    data.log_block_address = -1;
    ++number_of_free_block;
    move_cold_data();
}

void overwrite_block(uint lba, char* contents)
{
    auto& data = ftl->Blk_Table[lba];
    const int old_log = data.log_block_address;
    // The whole logical block is present in this request. No old page is needed.
    const bool first_write = data.written_count == 0 && old_log < 0;
    const int destination = first_write ? -1 : find_free_slot(WearOrder::Least);
    const uint target = first_write ? data.pba : ftl_log->Blk_Table[destination].pba;
    for (uint offset = 0; offset < PAGE_PER_BLOCK; ++offset) {
        NAND_Command(NAND_PROGRAM, target, offset, contents + offset * SECTOR_PER_PAGE);
    }
    std::fill_n(data.written, PAGE_PER_BLOCK, true);
    data.written_count = PAGE_PER_BLOCK;
    data.top_page = PAGE_PER_BLOCK;
    data.log_block_address = -1;
    ftl->page_writes += PAGE_PER_BLOCK;
    data.last_write = ftl->page_writes;

    if (destination >= 0) {
        std::swap(data.pba, ftl_log->Blk_Table[destination].pba);
        erase_Block(destination);
        if (old_log >= 0) {
            erase_Block(old_log);
            ++number_of_free_block;
        }
        move_cold_data();
    }
}

void erase_Block(uint slot)
{
    auto& log = ftl_log->Blk_Table[slot];
    NAND_Command(NAND_ERASE, log.pba, 0, nullptr);
    log.state = BLOCK_FREE;
    log.top_page = 0;
    log.added_pages = 0;
    log.sequential_prefix = false;
}
