#ifndef _ADDRESS_TRANS_H_
#define _ADDRESS_TRANS_H_

#include "header.h"

void read_page(uint lpa, char* contents);
void write_page(uint lpa, uint sector_offset, uint sectors, char* contents);

#endif
