#ifndef COMPILER_CODEGEN_BUILTINEMITTER_HPP_
#define COMPILER_CODEGEN_BUILTINEMITTER_HPP_

#include <unordered_map>

class CodeGenerator;

enum class BuiltinType // TODO: rename to "kind" or something clearer?
{
    PutStr,
    IntStr,
    GetInt,
    // ReadInt,
    // ReadFloat,
    // WriteInt,
    // WriteFloat
}; // TODO: move into the BuiltinEmitter class

struct BuiltinFunction // TODO: move into the BuiltinEmitter class
{
    BuiltinType type;
    bool used = false;
    void (*emitFunc)(CodeGenerator &codeGen);
};

class BuiltinEmitter
{
    public:
        BuiltinEmitter();

        void markUsed(BuiltinType type);
        void emitUsed(CodeGenerator &codeGen);

    private:
        std::unordered_map<BuiltinType, BuiltinFunction> functions_;

        static void emitPutStr(CodeGenerator &codeGen);
        static void emitIntStr(CodeGenerator &codeGen);
        static void emitGetInt(CodeGenerator &codeGen);

        // static void emitReadInt(CodeGenerator &codeGen);
        // static void emitReadFloat(CodeGenerator &codeGen);
        // static void emitWriteInt(CodeGenerator &codeGen);
        // static void emitWriteFloat(CodeGenerator &codeGen);
};

#endif /* COMPILER_CODEGEN_BUILTINEMITTER_HPP_ */
