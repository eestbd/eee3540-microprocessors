#ifndef _FTL_H_
#define _FTL_H_

#include "header.h"

enum class MergeHeat { Unknown, Cold, Hot };

constexpr double full_merge_hot_threshold = 6.0;

MergeHeat full_merge_heat(uint lba, double* score = nullptr);

void FTL_Write(uint LSA, int length, char* data);
void FTL_Read(uint LSA, int length, char* data);
void FTL_Run(uint LSA, uint length, uint r_w, char* data);

#endif
