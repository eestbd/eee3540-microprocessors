#ifndef _FTL_H_
#define _FTL_H_

#include "header.h"

#ifndef IDEA_C_POLICY
#define IDEA_C_POLICY 2
#endif

enum class MergeTarget { WriteCount, Reerase };
enum class MergeRisk { Unknown, Low, High };

static_assert(IDEA_C_POLICY == 1 || IDEA_C_POLICY == 2, "IDEA_C_POLICY must be 1 or 2");
constexpr MergeTarget active_merge_target =
    IDEA_C_POLICY == 1 ? MergeTarget::WriteCount : MergeTarget::Reerase;

MergeRisk full_merge_risk(uint lba, MergeTarget target, double* score = nullptr);

void FTL_Write(uint LSA, int length, char* data);
void FTL_Read(uint LSA, int length, char* data);
void FTL_Run(uint LSA, uint length, uint r_w, char* data);

#endif
