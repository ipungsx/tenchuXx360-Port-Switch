#include "tenchu_funcs.h"

// 0x82360D24: 20-byte block the analysis never registered as a function. Two
// callers branch here (0x82360C48 in sub_82360C40, 0x82360B94 in sub_82360B90).
// Decoded from the loaded image:
//   addi r1,r1,0x160 ; addi r12,r1,-0x70 ; bl __restfpr_14 ; b __restgprlr_18
// A two-stage epilogue: restore the FPRs, then the GPRs and LR.
DEFINE_REX_FUNC(sub_82360D24) {
  REX_FUNC_PROLOGUE();
  ctx.r1.s64 = ctx.r1.s64 + 0x160;
  ctx.r12.s64 = ctx.r1.s64 + -0x70;
  __restfpr_14(ctx, base);
  __restgprlr_18(ctx, base);
  return;
}
