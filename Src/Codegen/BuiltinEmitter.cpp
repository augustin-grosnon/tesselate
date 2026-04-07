#include "Codegen/BuiltinEmitter.hpp"
#include "Codegen/CodeGenerator.hpp"
#include <format>

void BuiltinEmitter::emitUsed(CodeGenerator &codeGen)
{
    for (auto &func : builtins_)
    {
        if (func.used)
        {
            func.emitFunc(codeGen);
        }
    }
}

void BuiltinEmitter::emitPutStr(CodeGenerator &codeGen)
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

void BuiltinEmitter::emitIntStr(CodeGenerator &codeGen)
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

void BuiltinEmitter::emitErrorLiteral(CodeGenerator &codeGen, std::string_view message)
{
    for (const char c : message)
    {
        codeGen.emitText(std::format("          addi r1,r0,{}", static_cast<int>(static_cast<unsigned char>(c))));
        codeGen.emitText("          putc r1");
    }
}

void BuiltinEmitter::emitInvalidInput(CodeGenerator &codeGen)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for invalid input and halt");
    codeGen.emitText("");
    codeGen.emitText("invalid_input");
    emitErrorLiteral(codeGen, "Runtime error: invalid input\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitIndexOutOfBounds(CodeGenerator &codeGen)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for index out of bounds and halt");
    codeGen.emitText("");
    codeGen.emitText("index_out_of_bounds");
    emitErrorLiteral(codeGen, "Runtime error: index out of bounds\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitDivisionByZero(CodeGenerator &codeGen)
{
    codeGen.emitIntentComment("Runtime helper: runtime error for division by zero and halt");
    codeGen.emitText("");
    codeGen.emitText("division_by_zero");
    emitErrorLiteral(codeGen, "Runtime error: division by zero\r\n");
    codeGen.emitText("          hlt");
}

void BuiltinEmitter::emitGetInt(CodeGenerator &codeGen)
{
    codeGen.emitIntentComment("Runtime helper: strict integer input");
    codeGen.emitText("");
    codeGen.emitText("getint");
    codeGen.emitText("          addi r1,r0,0");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("          addi r6,r0,0");
    codeGen.emitText("getint1");
    codeGen.emitIntentComment("Stop on line terminators and reject malformed sign/character sequences");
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

void BuiltinEmitter::emitGetFloat(CodeGenerator &codeGen)
{
    codeGen.emitIntentComment("Runtime helper: strict fixed-point float input");
    codeGen.emitText("");
    codeGen.emitText("getfloat");
    codeGen.emitText("          addi r1,r0,0");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          addi r5,r0,0");
    codeGen.emitText("          addi r6,r0,0");
    codeGen.emitText("          addi r7,r0,0");
    codeGen.emitText("          addi r8,r0,0");
    codeGen.emitText("          addi r9,r0,0");
    codeGen.emitText("getfloat1");
    codeGen.emitIntentComment("Accept one optional sign, one decimal point, and up to three fractional digits");
    codeGen.emitText("          getc r3");
    codeGen.emitText("          ceqi r4,r3,10");
    codeGen.emitText("          bnz  r4,getfloat_done");
    codeGen.emitText("          ceqi r4,r3,13");
    codeGen.emitText("          bnz  r4,getfloat_done");
    codeGen.emitText("          ceqi r4,r3,45");
    codeGen.emitText("          bnz  r4,getfloat_sign_minus");
    codeGen.emitText("          ceqi r4,r3,43");
    codeGen.emitText("          bnz  r4,getfloat_sign_plus");
    codeGen.emitText("          ceqi r4,r3,46");
    codeGen.emitText("          bnz  r4,getfloat_dot");
    codeGen.emitText("          clti r4,r3,48");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          cgti r4,r3,57");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          subi r3,r3,48");
    codeGen.emitText("          ceqi r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat_int");
    codeGen.emitText("          cgti r4,r6,2");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          muli r7,r7,10");
    codeGen.emitText("          add  r7,r7,r3");
    codeGen.emitText("          addi r6,r6,1");
    codeGen.emitText("          addi r8,r0,1");
    codeGen.emitText("          j    getfloat1");
    codeGen.emitText("getfloat_int");
    codeGen.emitText("          muli r1,r1,10");
    codeGen.emitText("          add  r1,r1,r3");
    codeGen.emitText("          addi r8,r0,1");
    codeGen.emitText("          j    getfloat1");
    codeGen.emitText("getfloat_sign_minus");
    codeGen.emitText("          cnei r4,r8,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          cnei r4,r9,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          addi r2,r0,1");
    codeGen.emitText("          addi r9,r0,1");
    codeGen.emitText("          j    getfloat1");
    codeGen.emitText("getfloat_sign_plus");
    codeGen.emitText("          cnei r4,r8,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          cnei r4,r9,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          addi r9,r0,1");
    codeGen.emitText("          j    getfloat1");
    codeGen.emitText("getfloat_dot");
    codeGen.emitText("          cnei r4,r5,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitText("          addi r5,r0,1");
    codeGen.emitText("          addi r7,r0,0");
    codeGen.emitText("          j    getfloat1");
    codeGen.emitText("getfloat_done");
    codeGen.emitText("          ceqi r4,r8,0");
    codeGen.emitText("          bnz  r4,getfloat_fail");
    codeGen.emitIntentComment("Scale the parsed value to the fixed-point representation used by codegen");
    codeGen.emitText("          muli r1,r1,1000");
    codeGen.emitText("          ceqi r4,r6,1");
    codeGen.emitText("          bnz  r4,getfloat_scale1");
    codeGen.emitText("          ceqi r4,r6,2");
    codeGen.emitText("          bnz  r4,getfloat_scale2");
    codeGen.emitText("          j    getfloat_scale_done");
    codeGen.emitText("getfloat_scale1");
    codeGen.emitText("          muli r7,r7,100");
    codeGen.emitText("          j    getfloat_scale_done");
    codeGen.emitText("getfloat_scale2");
    codeGen.emitText("          muli r7,r7,10");
    codeGen.emitText("getfloat_scale_done");
    codeGen.emitText("          add  r1,r1,r7");
    codeGen.emitText("          ceqi r4,r2,0");
    codeGen.emitText("          bnz  r4,getfloat_ret");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitText("getfloat_ret");
    codeGen.emitText("          add  r13,r1,r0");
    codeGen.emitText("          jr   r15");
    codeGen.emitText("getfloat_fail");
    codeGen.emitText("          jl   r15,invalid_input");

}
