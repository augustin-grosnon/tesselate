#ifndef COMPILER_CODEGEN_BUILTINEMITTER_HPP_
#define COMPILER_CODEGEN_BUILTINEMITTER_HPP_

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

class CodeGenerator;

enum class BuiltinKind : uint8_t
{
    PutStr,
    IntStr,
    InvalidInput,
    IndexOutOfBounds,
    DivisionByZero,
    GetInt,
    GetFloat,
    GetFloat64,
    PutFloat64,
    FloatAdd64,
    FloatSub64,
    FloatMul64,
    FloatDiv64,
    FloatCmp64,
    BuiltinCount
};

template <BuiltinKind K>
concept ValidBuiltin = (K != BuiltinKind::BuiltinCount);

class BuiltinEmitter
{
    public:
        struct Entry
        {
            BuiltinKind type = BuiltinKind::BuiltinCount;
            bool used = false;
            void (*emitFunc)(CodeGenerator &codeGen){};
        };

        template <BuiltinKind K> requires ValidBuiltin<K>
        void markUsed()
        {
            builtins_[std::to_underlying(K)].used = true;
            if constexpr (K == BuiltinKind::FloatDiv64)
            {
                builtins_[std::to_underlying(BuiltinKind::DivisionByZero)].used = true;
            }
        }

        void emitUsed(CodeGenerator &codeGen);
        void reset();

    private:
        static void emitPutStr(CodeGenerator &codeGen);
        static void emitIntStr(CodeGenerator &codeGen);
        static void emitErrorLiteral(CodeGenerator &codeGen, std::string_view message);
        static void emitInvalidInput(CodeGenerator &codeGen);
        static void emitIndexOutOfBounds(CodeGenerator &codeGen);
        static void emitDivisionByZero(CodeGenerator &codeGen);
        static void emitGetInt(CodeGenerator &codeGen);
        static void emitGetFloat(CodeGenerator &codeGen);
        static void emitGetFloat64(CodeGenerator &codeGen);
        static void emitPutFloat64(CodeGenerator &codeGen);
        static void emitFloatAdd64(CodeGenerator &codeGen);
        static void emitFloatSub64(CodeGenerator &codeGen);
        static void emitFloatMul64(CodeGenerator &codeGen);
        static void emitFloatDiv64(CodeGenerator &codeGen);
        static void emitFloatCmp64(CodeGenerator &codeGen);

        static constexpr uint8_t builtinsSize_ = std::to_underlying(BuiltinKind::BuiltinCount);
        std::array<Entry, builtinsSize_> builtins_ =
        {{
            {.type=BuiltinKind::PutStr, .used=false, .emitFunc=emitPutStr},
            {.type=BuiltinKind::IntStr, .used=false, .emitFunc=emitIntStr},
            {.type=BuiltinKind::InvalidInput, .used=false, .emitFunc=emitInvalidInput},
            {.type=BuiltinKind::IndexOutOfBounds, .used=false, .emitFunc=emitIndexOutOfBounds},
            {.type=BuiltinKind::DivisionByZero, .used=false, .emitFunc=emitDivisionByZero},
            {.type=BuiltinKind::GetInt, .used=false, .emitFunc=emitGetInt},
            {.type=BuiltinKind::GetFloat, .used=false, .emitFunc=emitGetFloat},
            {.type=BuiltinKind::GetFloat64, .used=false, .emitFunc=emitGetFloat64},
            {.type=BuiltinKind::PutFloat64, .used=false, .emitFunc=emitPutFloat64},
            {.type=BuiltinKind::FloatAdd64, .used=false, .emitFunc=emitFloatAdd64},
            {.type=BuiltinKind::FloatSub64, .used=false, .emitFunc=emitFloatSub64},
            {.type=BuiltinKind::FloatMul64, .used=false, .emitFunc=emitFloatMul64},
            {.type=BuiltinKind::FloatDiv64, .used=false, .emitFunc=emitFloatDiv64},
            {.type=BuiltinKind::FloatCmp64, .used=false, .emitFunc=emitFloatCmp64},
        }};
};

#endif /* COMPILER_CODEGEN_BUILTINEMITTER_HPP_ */
