#ifndef COMPILER_CODEGEN_BUILTINEMITTER_HPP_
#define COMPILER_CODEGEN_BUILTINEMITTER_HPP_

#include <cstdint>
#include <array>
#include <utility>

class CodeGenerator;

enum class BuiltinKind : uint8_t
{
    PutStr,
    IntStr,
    InvalidInput,
    GetInt,
    GetFloat,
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
        }

        void emitUsed(CodeGenerator &codeGen);

    private:
        static void emitPutStr(CodeGenerator &codeGen);
        static void emitIntStr(CodeGenerator &codeGen);
        static void emitInvalidInput(CodeGenerator &codeGen);
        static void emitGetInt(CodeGenerator &codeGen);
        static void emitGetFloat(CodeGenerator &codeGen);

        static constexpr uint8_t builtinsSize_ = std::to_underlying(BuiltinKind::BuiltinCount);
        static inline std::array<Entry, builtinsSize_> builtins_ =
        {{
            {BuiltinKind::PutStr, false, emitPutStr},
            {BuiltinKind::IntStr, false, emitIntStr},
            {BuiltinKind::InvalidInput, false, emitInvalidInput},
            {BuiltinKind::GetInt, false, emitGetInt},
            {BuiltinKind::GetFloat, false, emitGetFloat},
        }};
};

#endif /* COMPILER_CODEGEN_BUILTINEMITTER_HPP_ */
