#ifndef _GARBAGE_COLLECTION_H_
#define _GARBAGE_COLLECTION_H_

#include "header.h"

int allocate_log_block(uint lba);
bool compact_full_log(int slot);
void GarbageCollection(int selected_victim = -1);
void overwrite_block(uint lba, char* contents);
void erase_Block(uint slot);

#endif
