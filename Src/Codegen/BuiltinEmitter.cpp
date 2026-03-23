#include "Codegen/BuiltinEmitter.hpp"
#include "Codegen/CodeGenerator.hpp"

BuiltinEmitter::BuiltinEmitter()
{
    functions_.emplace(BuiltinType::PutStr, BuiltinFunction{.type=BuiltinType::PutStr, .emitFunc=emitPutStr});
    functions_.emplace(BuiltinType::IntStr, BuiltinFunction{.type=BuiltinType::IntStr, .emitFunc=emitIntStr});
    functions_.emplace(BuiltinType::GetInt, BuiltinFunction{.type=BuiltinType::GetInt, .emitFunc=emitGetInt});
    // TODO: do this at compile time instead
    // functions_.emplace(BuiltinType::ReadInt, BuiltinFunction{.type=BuiltinType::ReadInt, .emitFunc=emitReadInt});
    // functions_.emplace(BuiltinType::ReadFloat, BuiltinFunction{.type=BuiltinType::ReadFloat, .emitFunc=emitReadFloat});
    // functions_.emplace(BuiltinType::WriteInt, BuiltinFunction{.type=BuiltinType::WriteInt, .emitFunc=emitWriteInt});
    // functions_.emplace(BuiltinType::WriteFloat, BuiltinFunction{.type=BuiltinType::WriteFloat, .emitFunc=emitWriteFloat});
}

void BuiltinEmitter::markUsed(BuiltinType type)
{
    auto it = functions_.find(type);
    if (it != functions_.end())
    {
        it->second.used = true;
    }
}

void BuiltinEmitter::emitUsed(CodeGenerator &codeGen)
{
    for (auto &[_, func] : functions_)
    {
        if (func.used)
        {
            func.emitFunc(codeGen);
        }
    }
}

void BuiltinEmitter::emitPutStr(CodeGenerator &codeGen)
{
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
    codeGen.emitText("");
    codeGen.emitText("intstr");
    codeGen.emitText("          lw   r13,-12(r14)");
    codeGen.emitText("          addi r13,r13,11");
    codeGen.emitText("          sb   0(r13),r0");
    codeGen.emitText("          lw   r1,-8(r14)");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("          cgei r3,r1,0");
    codeGen.emitText("          bnz  r3,intstr1");
    codeGen.emitText("          addi r2,r2,1");
    codeGen.emitText("          sub  r1,r0,r1");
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

void BuiltinEmitter::emitGetInt(CodeGenerator &codeGen)
{
    codeGen.emitText("");
    codeGen.emitText("getint");
    codeGen.emitText("          addi r1,r0,0");
    codeGen.emitText("          addi r2,r0,0");
    codeGen.emitText("getint1");
    codeGen.emitText("          getc r3");
    codeGen.emitText("          ceqi r4,r3,45");
    codeGen.emitText("          bnz  r4,getint_neg");
    codeGen.emitText("          ceqi r4,r3,10");
    codeGen.emitText("          bnz  r4,getint_done");
    codeGen.emitText("          ceqi r4,r3,13");
    codeGen.emitText("          bnz  r4,getint_done");
    codeGen.emitText("          clti r4,r3,48");
    codeGen.emitText("          bnz  r4,getint1");
    codeGen.emitText("          cgti r4,r3,57");
    codeGen.emitText("          bnz  r4,getint1");
    codeGen.emitText("          subi r3,r3,48");
    codeGen.emitText("          muli r1,r1,10");
    codeGen.emitText("          add  r1,r1,r3");
    codeGen.emitText("          j    getint1");
    codeGen.emitText("getint_neg");
    codeGen.emitText("          addi r2,r0,1");
    codeGen.emitText("          j    getint1");
    codeGen.emitText("getint_done");
    codeGen.emitText("          ceqi r4,r2,0");
    codeGen.emitText("          bnz  r4,getint2");
    codeGen.emitText("          sub  r1,r0,r1");
    codeGen.emitText("getint2");
    codeGen.emitText("          add  r13,r1,r0");
    codeGen.emitText("          jr   r15");
}

// void BuiltinEmitter::emitReadInt(CodeGenerator &codeGen)
// {

// }

// void BuiltinEmitter::emitReadFloat(CodeGenerator &codeGen)
// {

// }

// void BuiltinEmitter::emitWriteInt(CodeGenerator &codeGen)
// {

// }

// void BuiltinEmitter::emitWriteFloat(CodeGenerator &codeGen)
// {

// }
