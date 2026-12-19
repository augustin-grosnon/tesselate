#include "tesselate/Codegen/BuiltinEmitter.hpp"

#include "tesselate/Codegen/CodeGenerator.hpp"

#include <format>
#include <string_view>

void BuiltinEmitter::emitUsed(
    CodeGenerator& codeGen
)
{
    for (auto& func : builtins_)
    {
        if (func.used)
        {
            func.emitFunc(codeGen);
        }
    }
}

void BuiltinEmitter::reset()
{
    for (auto& builtin : builtins_)
    {
        builtin.used = false;
    }
}

void BuiltinEmitter::emitPutStr(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: print string");
    codeGen.emitText("");
    codeGen.emitText("putstr");
    codeGen.emitText("          lw   r1,-8(r14)");
    codeGen.emitText("putstr1");
    codeGen.emitText("          lb   r2,0(r1)");
    codeGen.emitText("          ceqi r3,r2,0");
    codeGen.emitText("          bnz  r3,putstr2");
    codeGen.emitText("          putc r2");
    codeGen.emitText("          addi r1,r1,1");
    codeGen.emitText("          j    putstr1");
    codeGen.emitText("putstr2");
    codeGen.emitText("          jr   r15");
}

void BuiltinEmitter::emitIntStr(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: integer to string");
    codeGen.emitText("");
    codeGen.emitText("intstr");
    codeGen.emitText("          lw   r13,-12(r14)");
    codeGen.emitIntentComment("Reserve space for the NUL terminator and the longest signed value");
    codeGen.emitText("          addi r13,r13,23");
    codeGen.emitText("          sb   0(r13),r0");
    codeGen.emitIntentComment("Separate sign handling from magnitude conversion");
    codeGen.emitText("          lw   r1,-8(r14)");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          cgei r3,r1,0");
    codeGen.emitText("          bnz  r3,intstr1");
    codeGen.emitText("          addi r2,r2,1");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitIntentComment("Build the decimal string backwards one digit at a time");
    codeGen.emitText("intstr1");
    codeGen.emitText("          addi r3,r1,0");
    codeGen.emitText("          modi r3,r3,10");
    codeGen.emitText("          addi r3,r3,48");
    codeGen.emitText("          subi r13,r13,1");
    codeGen.emitText("          sb   0(r13),r3");
    codeGen.emitText("          divi r1,r1,10");
    codeGen.emitText("          cnei r3,r1,0");
    codeGen.emitText("          bnz  r3,intstr1");
    codeGen.emitText("          ceqi r3,r2,0");
    codeGen.emitText("          bnz  r3,intstr2");
    codeGen.emitText("          subi r13,r13,1");
    codeGen.emitText("          addi r3,r0,45");
    codeGen.emitText("          sb   0(r13),r3");
    codeGen.emitText("intstr2");
    codeGen.emitText("          jr   r15");
}

void BuiltinEmitter::emitErrorLiteral(
    CodeGenerator& codeGen, std::string_view message
)
{
    for (const char c : message)
    {
        codeGen.emitText(
            std::format("          addi r1,r0,{}", static_cast<int>(static_cast<unsigned char>(c)))
        );
        codeGen.emitText("          putc r1");
    }
}

void BuiltinEmitter::emitInvalidInput(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for invalid input and halt");
    codeGen.emitText("");
    codeGen.emitText("invalid_input");
    emitErrorLiteral(codeGen, "Runtime error: invalid input\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitIndexOutOfBounds(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for index out of bounds and halt");
    codeGen.emitText("");
    codeGen.emitText("index_out_of_bounds");
    emitErrorLiteral(codeGen, "Runtime error: index out of bounds\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitDivisionByZero(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for division by zero and halt");
    codeGen.emitText("");
    codeGen.emitText("division_by_zero");
    emitErrorLiteral(codeGen, "Runtime error: division by zero\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitGetInt(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: strict integer input");
    codeGen.emitText("");
    codeGen.emitText("getint");
    codeGen.emitText("          addi r1,r0,0");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("          addi r6,r0,0");
    codeGen.emitText("getint1");
    codeGen.emitIntentComment(
        "Stop on line terminators and reject malformed sign/character sequences"
    );
    codeGen.emitText("          getc r3");
    codeGen.emitText("          ceqi r4,r3,10");
    codeGen.emitText("          bnz  r4,getint_done");
    codeGen.emitText("          ceqi r4,r3,13");
    codeGen.emitText("          bnz  r4,getint_done");
    codeGen.emitText("          ceqi r4,r3,45");
    codeGen.emitText("          bnz  r4,getint_sign_minus");
    codeGen.emitText("          ceqi r4,r3,43");
    codeGen.emitText("          bnz  r4,getint_sign_plus");
    codeGen.emitText("          clti r4,r3,48");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          cgti r4,r3,57");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          subi r3,r3,48");
    codeGen.emitText("          muli r1,r1,10");
    codeGen.emitText("          add  r1,r1,r3");
    codeGen.emitText("          addi r5,r0,1");
    codeGen.emitText("          j    getint1");
    codeGen.emitText("getint_sign_minus");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          cnei r4,r6,0");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          addi r2,r0,1");
    codeGen.emitText("          addi r6,r0,1");
    codeGen.emitText("          j    getint1");
    codeGen.emitText("getint_sign_plus");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          cnei r4,r6,0");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          addi r6,r0,1");
    codeGen.emitText("          j    getint1");
    codeGen.emitText("getint_done");
    codeGen.emitText("          ceqi r4,r5,0");
    codeGen.emitText("          bnz  r4,getint_fail");
    codeGen.emitText("          ceqi r4,r2,0");
    codeGen.emitText("          bnz  r4,getint2");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitText("getint2");
    codeGen.emitText("          add  r13,r1,r0");
    codeGen.emitText("          jr   r15");
    codeGen.emitText("getint_fail");
    codeGen.emitText("          jl   r15,invalid_input");
}

void BuiltinEmitter::emitGetFloat(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: strict decimal float input");
    codeGen.emitText("");
    codeGen.emitText("getfloat");
    codeGen.emitIntentComment(
        "Delegate parsing to the float64 input helper and reject malformed input"
    );
    codeGen.emitText("          sw   -36(r14),r15");
    codeGen.emitText("          jl   r15,getfloat64");
    codeGen.emitText("          ceqi r2,r12,0");
    codeGen.emitText("          bnz  r2,getfloat_ret");
    codeGen.emitText("          jl   r15,invalid_input");
    codeGen.emitText("getfloat_ret");
    codeGen.emitText("          lw   r15,-36(r14)");
    codeGen.emitText("          jr   r15");
}

void BuiltinEmitter::emitGetFloat64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: decimal float64 input");
    codeGen.emitText("");
    codeGen.emitText("getfloat64");
    codeGen.emitIntentComment(
        "Read an optional sign, integer part, and fractional part from stdin"
    );
    codeGen.emitText("          add  r10,r15,r0");
    codeGen.emitText("          addi r1,r0,0");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("          addi r6,r0,0");
    codeGen.emitText("          addi r7,r0,0");
    codeGen.emitText("          addi r8,r0,0");
    codeGen.emitText("getfloat64_read");
    codeGen.emitText("          getc r3");
    codeGen.emitText("          ceqi r4,r3,10");
    codeGen.emitText("          bnz  r4,getfloat64_done");
    codeGen.emitText("          ceqi r4,r3,13");
    codeGen.emitText("          bnz  r4,getfloat64_done");
    codeGen.emitText("          ceqi r4,r3,45");
    codeGen.emitText("          bnz  r4,getfloat64_minus");
    codeGen.emitText("          ceqi r4,r3,43");
    codeGen.emitText("          bnz  r4,getfloat64_plus");
    codeGen.emitText("          ceqi r4,r3,46");
    codeGen.emitText("          bnz  r4,getfloat64_dot");
    codeGen.emitText("          clti r4,r3,48");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          cgti r4,r3,57");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          subi r3,r3,48");
    codeGen.emitText("          muli r1,r1,10");
    codeGen.emitText("          add  r1,r1,r3");
    codeGen.emitText("          cnei r4,r6,0");
    codeGen.emitText("          bz   r4,getfloat64_mark_digit");
    codeGen.emitText("          addi r2,r2,1");
    codeGen.emitText("getfloat64_mark_digit");
    codeGen.emitText("          addi r5,r0,1");
    codeGen.emitText("          j    getfloat64_read");
    codeGen.emitText("getfloat64_minus");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          cnei r4,r7,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          addi r7,r0,1");
    codeGen.emitText("          addi r8,r0,1");
    codeGen.emitText("          j    getfloat64_read");
    codeGen.emitText("getfloat64_plus");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          cnei r4,r7,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          addi r7,r0,1");
    codeGen.emitText("          j    getfloat64_read");
    codeGen.emitText("getfloat64_dot");
    codeGen.emitText("          cnei r4,r6,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          addi r6,r0,1");
    codeGen.emitText("          j    getfloat64_read");
    codeGen.emitText("getfloat64_done");
    codeGen.emitIntentComment(
        "Normalize the parsed mantissa and exponent into the staged float representation"
    );
    codeGen.emitText("          ceqi r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat64_fail");
    codeGen.emitText("          ceqi r4,r8,0");
    codeGen.emitText("          bnz  r4,getfloat64_norm");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitText("getfloat64_norm");
    codeGen.emitText("          ceqi r4,r1,0");
    codeGen.emitText("          bnz  r4,getfloat64_zero");
    codeGen.emitText("getfloat64_norm_loop");
    codeGen.emitText("          clei r4,r2,0");
    codeGen.emitText("          bnz  r4,getfloat64_ret");
    codeGen.emitText("          modi r6,r1,10");
    codeGen.emitText("          cnei r4,r6,0");
    codeGen.emitText("          bnz  r4,getfloat64_ret");
    codeGen.emitText("          divi r1,r1,10");
    codeGen.emitText("          subi r2,r2,1");
    codeGen.emitText("          j    getfloat64_norm_loop");
    codeGen.emitText("getfloat64_zero");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("getfloat64_ret");
    codeGen.emitText("          add  r13,r1,r0");
    codeGen.emitText("          add  r12,r2,r0");
    codeGen.emitText("          jr   r10");
    codeGen.emitText("getfloat64_fail");
    codeGen.emitText("          jl   r15,invalid_input");
}

void BuiltinEmitter::emitPutFloat64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: decimal float64 output with full precision");
    codeGen.emitText("");
    codeGen.emitText("putfloat64");
    codeGen.emitIntentComment(
        "Preserve the caller state that the print helper reuses as scratch registers"
    );
    codeGen.emitText("          add  r10,r15,r0");
    codeGen.emitText("          sw   -32(r14),r11");
    codeGen.emitText("          lw   r4,-8(r14)");
    codeGen.emitText("          lw   r1,0(r4)");
    codeGen.emitText("          lw   r2,4(r4)");
    codeGen.emitText("          add  r6,r2,r0");
    codeGen.emitText("          sw   -36(r14),r6");
    codeGen.emitText("          clti r3,r1,0");
    codeGen.emitText("          bz   r3,putfloat64_sign_done");
    codeGen.emitText("          addi r11,r0,45");
    codeGen.emitText("          putc r11");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitText("putfloat64_sign_done");
    codeGen.emitText("          clti r3,r6,0");
    codeGen.emitText("          bz   r3,putfloat64_scale_nonneg");
    codeGen.emitText("          addi r6,r0,0");
    codeGen.emitText("          sw   -36(r14),r6");
    codeGen.emitText("putfloat64_scale_nonneg");
    codeGen.emitText("          ceqi r3,r6,0");
    codeGen.emitText("          bnz  r3,putfloat64_print_int");
    codeGen.emitIntentComment(
        "Print the integer part first, then emit all fractional digits with zero padding"
    );
    codeGen.emitText("          addi r5,r0,1");
    codeGen.emitText("          lw   r6,-36(r14)");
    codeGen.emitText("putfloat64_pow_loop");
    codeGen.emitText("          ceqi r3,r6,0");
    codeGen.emitText("          bnz  r3,putfloat64_pow_done");
    codeGen.emitText("          muli r5,r5,10");
    codeGen.emitText("          subi r6,r6,1");
    codeGen.emitText("          j    putfloat64_pow_loop");
    codeGen.emitText("putfloat64_pow_done");
    codeGen.emitText("          ceqi r3,r5,0");
    codeGen.emitText("          bz   r3,putfloat64_pow_safe");
    codeGen.emitText("          addi r5,r0,1");
    codeGen.emitText("putfloat64_pow_safe");
    codeGen.emitText("          div  r6,r1,r5");
    codeGen.emitText("          mod  r7,r1,r5");
    codeGen.emitText("          sw   -8(r14),r6");
    codeGen.emitText("          addi r6,r0,cg_out_buf");
    codeGen.emitText("          sw   -12(r14),r6");
    codeGen.emitText("          jl   r15,intstr");
    codeGen.emitText("          sw   -8(r14),r13");
    codeGen.emitText("          jl   r15,putstr");
    codeGen.emitText("          addi r11,r0,46");
    codeGen.emitText("          putc r11");
    codeGen.emitText("          divi r8,r5,10");
    codeGen.emitText("          lw   r6,-36(r14)");
    codeGen.emitText("putfloat64_frac_loop");
    codeGen.emitText("          ceqi r3,r6,0");
    codeGen.emitText("          bnz  r3,putfloat64_ret");
    codeGen.emitText("          ceqi r3,r8,0");
    codeGen.emitText("          bnz  r3,putfloat64_frac_zero");
    codeGen.emitText("          div  r11,r7,r8");
    codeGen.emitText("          addi r11,r11,48");
    codeGen.emitText("          putc r11");
    codeGen.emitText("          mod  r7,r7,r8");
    codeGen.emitText("          j    putfloat64_frac_next");
    codeGen.emitText("putfloat64_frac_zero");
    codeGen.emitText("          addi r11,r0,48");
    codeGen.emitText("          putc r11");
    codeGen.emitText("putfloat64_frac_next");
    codeGen.emitText("          divi r8,r8,10");
    codeGen.emitText("          subi r6,r6,1");
    codeGen.emitText("          j    putfloat64_frac_loop");
    codeGen.emitText("putfloat64_print_int");
    codeGen.emitText("          sw   -8(r14),r1");
    codeGen.emitText("          addi r6,r0,cg_out_buf");
    codeGen.emitText("          sw   -12(r14),r6");
    codeGen.emitText("          jl   r15,intstr");
    codeGen.emitText("          sw   -8(r14),r13");
    codeGen.emitText("          jl   r15,putstr");
    codeGen.emitText("putfloat64_ret");
    codeGen.emitText("          lw   r11,-32(r14)");
    codeGen.emitText("          jr   r10");
}

void BuiltinEmitter::emitFloatAdd64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: staged float64 addition");
    codeGen.emitText("");
    codeGen.emitText("float_add64");
    codeGen.emitIntentComment("Align the staged decimal exponents before adding mantissas");
    codeGen.emitText("          add  r10,r15,r0");
    codeGen.emitText("          add  r4,r1,r0");
    codeGen.emitText("          add  r5,r12,r0");
    codeGen.emitText("          add  r6,r2,r0");
    codeGen.emitText("          add  r7,r3,r0");
    codeGen.emitText("          clti r9,r5,0");
    codeGen.emitText("          bz   r9,float_add64_s1_nonneg");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("float_add64_s1_nonneg");
    codeGen.emitText("          cgei r9,r5,19");
    codeGen.emitText("          bz   r9,float_add64_s1_bounded");
    codeGen.emitText("          addi r5,r0,18");
    codeGen.emitText("float_add64_s1_bounded");
    codeGen.emitText("          clti r9,r7,0");
    codeGen.emitText("          bz   r9,float_add64_s2_nonneg");
    codeGen.emitText("          addi r7,r0,0");
    codeGen.emitText("float_add64_s2_nonneg");
    codeGen.emitText("          cgei r9,r7,19");
    codeGen.emitText("          bz   r9,float_add64_s2_bounded");
    codeGen.emitText("          addi r7,r0,18");
    codeGen.emitText("float_add64_s2_bounded");
    codeGen.emitText("          sub  r8,r5,r7");
    codeGen.emitText("          clti r9,r8,0");
    codeGen.emitText("          bnz  r9,float_add64_rhs_bigger");
    codeGen.emitText("float_add64_lhs_loop");
    codeGen.emitText("          ceqi r9,r8,0");
    codeGen.emitText("          bnz  r9,float_add64_aligned");
    codeGen.emitText("          muli r6,r6,10");
    codeGen.emitText("          subi r8,r8,1");
    codeGen.emitText("          j    float_add64_lhs_loop");
    codeGen.emitText("float_add64_rhs_bigger");
    codeGen.emitText("          sub  r8,r0,r8");
    codeGen.emitText("float_add64_rhs_loop");
    codeGen.emitText("          ceqi r9,r8,0");
    codeGen.emitText("          bnz  r9,float_add64_use_rhs");
    codeGen.emitText("          muli r4,r4,10");
    codeGen.emitText("          subi r8,r8,1");
    codeGen.emitText("          j    float_add64_rhs_loop");
    codeGen.emitText("float_add64_use_rhs");
    codeGen.emitText("          add  r5,r7,r0");
    codeGen.emitText("float_add64_aligned");
    codeGen.emitIntentComment("Add the aligned mantissas and normalize the result");
    codeGen.emitText("          add  r13,r4,r6");
    codeGen.emitText("          add  r12,r5,r0");
    codeGen.emitText("          ceqi r9,r13,0");
    codeGen.emitText("          bz   r9,float_add64_norm");
    codeGen.emitText("          addi r12,r0,0");
    codeGen.emitText("          jr   r10");
    codeGen.emitText("float_add64_norm");
    codeGen.emitText("          clei r9,r12,0");
    codeGen.emitText("          bnz  r9,float_add64_ret");
    codeGen.emitText("          modi r8,r13,10");
    codeGen.emitText("          cnei r9,r8,0");
    codeGen.emitText("          bnz  r9,float_add64_ret");
    codeGen.emitText("          divi r13,r13,10");
    codeGen.emitText("          subi r12,r12,1");
    codeGen.emitText("          j    float_add64_norm");
    codeGen.emitText("float_add64_ret");
    codeGen.emitText("          jr   r10");
}

void BuiltinEmitter::emitFloatSub64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: staged float64 subtraction");
    codeGen.emitText("");
    codeGen.emitText("float_sub64");
    codeGen.emitText("          sw   -36(r14),r15");
    codeGen.emitText("          sub  r2,r0,r2");
    codeGen.emitText("          jl   r15,float_add64");
    codeGen.emitText("          lw   r15,-36(r14)");
    codeGen.emitText("          jr   r15");
}

void BuiltinEmitter::emitFloatMul64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: staged float64 multiplication");
    codeGen.emitText("");
    codeGen.emitText("float_mul64");
    codeGen.emitText("          add  r10,r15,r0");
    codeGen.emitText("          mul  r13,r1,r2");
    codeGen.emitText("          add  r12,r12,r3");
    codeGen.emitText("          ceqi r9,r13,0");
    codeGen.emitText("          bz   r9,float_mul64_norm");
    codeGen.emitText("          addi r12,r0,0");
    codeGen.emitText("          jr   r10");
    codeGen.emitText("float_mul64_norm");
    codeGen.emitText("          clei r9,r12,0");
    codeGen.emitText("          bnz  r9,float_mul64_ret");
    codeGen.emitText("          modi r8,r13,10");
    codeGen.emitText("          cnei r9,r8,0");
    codeGen.emitText("          bnz  r9,float_mul64_ret");
    codeGen.emitText("          divi r13,r13,10");
    codeGen.emitText("          subi r12,r12,1");
    codeGen.emitText("          j    float_mul64_norm");
    codeGen.emitText("float_mul64_ret");
    codeGen.emitText("          jr   r10");
}

void BuiltinEmitter::emitFloatDiv64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: staged float64 division");
    codeGen.emitText("");
    codeGen.emitText("float_div64");
    codeGen.emitText("          add  r10,r15,r0");
    codeGen.emitText("          ceqi r9,r2,0");
    codeGen.emitText("          bnz  r9,division_by_zero");
    codeGen.emitText("          add  r4,r1,r0");
    codeGen.emitText("          add  r5,r12,r0");
    codeGen.emitText("          add  r6,r2,r0");
    codeGen.emitText("          add  r7,r3,r0");
    codeGen.emitText("          addi r8,r0,6");
    codeGen.emitText("float_div64_prec");
    codeGen.emitText("          ceqi r9,r8,0");
    codeGen.emitText("          bnz  r9,float_div64_do");
    codeGen.emitText("          muli r4,r4,10");
    codeGen.emitText("          addi r5,r5,1");
    codeGen.emitText("          subi r8,r8,1");
    codeGen.emitText("          j    float_div64_prec");
    codeGen.emitText("float_div64_do");
    codeGen.emitText("          div  r13,r4,r6");
    codeGen.emitText("          sub  r12,r5,r7");
    codeGen.emitText("float_div64_scale_fix");
    codeGen.emitText("          clti r9,r12,0");
    codeGen.emitText("          bz   r9,float_div64_norm_start");
    codeGen.emitText("          muli r13,r13,10");
    codeGen.emitText("          addi r12,r12,1");
    codeGen.emitText("          j    float_div64_scale_fix");
    codeGen.emitText("float_div64_norm_start");
    codeGen.emitText("          ceqi r9,r13,0");
    codeGen.emitText("          bz   r9,float_div64_norm");
    codeGen.emitText("          addi r12,r0,0");
    codeGen.emitText("          jr   r10");
    codeGen.emitText("float_div64_norm");
    codeGen.emitText("          clei r9,r12,0");
    codeGen.emitText("          bnz  r9,float_div64_ret");
    codeGen.emitText("          modi r8,r13,10");
    codeGen.emitText("          cnei r9,r8,0");
    codeGen.emitText("          bnz  r9,float_div64_ret");
    codeGen.emitText("          divi r13,r13,10");
    codeGen.emitText("          subi r12,r12,1");
    codeGen.emitText("          j    float_div64_norm");
    codeGen.emitText("float_div64_ret");
    codeGen.emitText("          jr   r10");
}

void BuiltinEmitter::emitFloatCmp64(
    CodeGenerator& codeGen
)
{
    codeGen.emitIntentComment("Runtime helper: staged float64 comparison");
    codeGen.emitText("");
    codeGen.emitText("float_cmp64");
    codeGen.emitText("          add  r4,r1,r0");
    codeGen.emitText("          add  r5,r12,r0");
    codeGen.emitText("          add  r6,r2,r0");
    codeGen.emitText("          add  r7,r3,r0");
    codeGen.emitText("          clti r9,r5,0");
    codeGen.emitText("          bz   r9,float_cmp64_s1_nonneg");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("float_cmp64_s1_nonneg");
    codeGen.emitText("          cgei r9,r5,19");
    codeGen.emitText("          bz   r9,float_cmp64_s1_bounded");
    codeGen.emitText("          addi r5,r0,18");
    codeGen.emitText("float_cmp64_s1_bounded");
    codeGen.emitText("          clti r9,r7,0");
    codeGen.emitText("          bz   r9,float_cmp64_s2_nonneg");
    codeGen.emitText("          addi r7,r0,0");
    codeGen.emitText("float_cmp64_s2_nonneg");
    codeGen.emitText("          cgei r9,r7,19");
    codeGen.emitText("          bz   r9,float_cmp64_s2_bounded");
    codeGen.emitText("          addi r7,r0,18");
    codeGen.emitText("float_cmp64_s2_bounded");
    codeGen.emitText("          sub  r8,r5,r7");
    codeGen.emitText("          clti r9,r8,0");
    codeGen.emitText("          bnz  r9,float_cmp64_rhs_bigger");
    codeGen.emitText("float_cmp64_lhs_loop");
    codeGen.emitText("          ceqi r9,r8,0");
    codeGen.emitText("          bnz  r9,float_cmp64_compare");
    codeGen.emitText("          muli r6,r6,10");
    codeGen.emitText("          subi r8,r8,1");
    codeGen.emitText("          j    float_cmp64_lhs_loop");
    codeGen.emitText("float_cmp64_rhs_bigger");
    codeGen.emitText("          sub  r8,r0,r8");
    codeGen.emitText("float_cmp64_rhs_loop");
    codeGen.emitText("          ceqi r9,r8,0");
    codeGen.emitText("          bnz  r9,float_cmp64_compare");
    codeGen.emitText("          muli r4,r4,10");
    codeGen.emitText("          subi r8,r8,1");
    codeGen.emitText("          j    float_cmp64_rhs_loop");
    codeGen.emitText("float_cmp64_compare");
    codeGen.emitText("          clt  r9,r4,r6");
    codeGen.emitText("          bnz  r9,float_cmp64_lt");
    codeGen.emitText("          cgt  r9,r4,r6");
    codeGen.emitText("          bnz  r9,float_cmp64_gt");
    codeGen.emitText("          addi r13,r0,0");
    codeGen.emitText("          jr   r15");
    codeGen.emitText("float_cmp64_lt");
    codeGen.emitText("          addi r13,r0,-1");
    codeGen.emitText("          jr   r15");
    codeGen.emitText("float_cmp64_gt");
    codeGen.emitText("          addi r13,r0,1");
    codeGen.emitText("          jr   r15");
}
