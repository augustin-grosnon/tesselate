#ifndef COMPILER_CODEGEN_BUILTINEMITTER_HPP_
#define COMPILER_CODEGEN_BUILTINEMITTER_HPP_

#include <cstdint>
#include <array>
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
            BuiltinKind type;
            bool used = false;
            void (*emitFunc)(CodeGenerator &codeGen);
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
        static inline std::array<Entry, builtinsSize_> builtins_ =
        {{
            {BuiltinKind::PutStr, false, emitPutStr},
            {BuiltinKind::IntStr, false, emitIntStr},
            {BuiltinKind::InvalidInput, false, emitInvalidInput},
            {BuiltinKind::IndexOutOfBounds, false, emitIndexOutOfBounds},
            {BuiltinKind::DivisionByZero, false, emitDivisionByZero},
            {BuiltinKind::GetInt, false, emitGetInt},
            {BuiltinKind::GetFloat, false, emitGetFloat},
            {BuiltinKind::GetFloat64, false, emitGetFloat64},
            {BuiltinKind::PutFloat64, false, emitPutFloat64},
            {BuiltinKind::FloatAdd64, false, emitFloatAdd64},
            {BuiltinKind::FloatSub64, false, emitFloatSub64},
            {BuiltinKind::FloatMul64, false, emitFloatMul64},
            {BuiltinKind::FloatDiv64, false, emitFloatDiv64},
            {BuiltinKind::FloatCmp64, false, emitFloatCmp64},
        }};
};

#endif /* COMPILER_CODEGEN_BUILTINEMITTER_HPP_ */
