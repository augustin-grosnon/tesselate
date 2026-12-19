#ifndef COMPILER_CODEGEN_CODEGENERATOR_HPP_
#define COMPILER_CODEGEN_CODEGENERATOR_HPP_

#include "AST/ASTNode.hpp"
#include "Codegen/BuiltinEmitter.hpp"
#include "Codegen/CodegenError.hpp"
#include "Semantic/SymbolTable.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class CodeGenerator
{
    public:
        CodeGenerator(ASTNode *root, const SymbolTable &symbolTable, bool emitMoonComments = false,
                      const std::unordered_map<size_t, std::string> &sourceComments = {});

        auto writeToFile(const std::filesystem::path &path) -> bool;
        [[nodiscard]] auto errors() const -> const std::vector<CodegenError> & { return errorCollector_.errors(); }

        void emitText(const std::string &line);
        void emitIntentComment(std::string_view intent);
        void emitSourceComment(size_t line);
        void emitEvalExpr(ASTNode &node, std::string_view targetReg);
        void emitStoreToLValue(ASTNode &node, std::string_view valueReg);
        void generateStatement(ASTNode &node);
        void generateProgram();
        void generateFunction(ASTNode &node);
        void generateStatBlock(ASTNode &node);
        void generateFunctionCall(ASTNode &node, std::string_view targetReg);
        void generateRead(ASTNode &node);
        void generateWrite(ASTNode &node);
        auto allocLabel(std::string_view prefix) -> std::string;
        static auto sanitizeLabel(std::string_view raw) -> std::string;

    private:
        struct VariableInfo
        {
            std::string      label;
            std::string      type;
            std::vector<int> dimensions;
            size_t           elementSize      = 4;
            bool             isParameter      = false;
            bool             isArrayReference = false;
            size_t           slotBytes        = 4;
        };

        struct FunctionContext
        {
            std::string                                   label;
            std::unordered_map<std::string, VariableInfo> variables;
            std::unordered_map<std::string, VariableInfo> parameters;
            std::string                                   ownerClass;
            bool                                          isMain = false;
            size_t                                        nextFrameOffset = 8;
        };

        struct ResolvedType
        {
            std::string      baseType;
            std::vector<int> dimensions;
            bool             valid = false;
        };

        ASTNode                        *root_;
        const SymbolTable              &symbolTable_;
        BuiltinEmitter                  builtinEmitter_;
        CodegenErrorCollector           errorCollector_;
        std::vector<std::string>        text_;
        std::vector<std::string>        data_;
        std::unordered_set<std::string> dataLabels_;
        std::vector<FunctionContext>    functionStack_;
        std::unordered_map<std::string, int> classIds_;
        mutable std::unordered_map<std::string, std::optional<size_t>> memberOffsetCache_;
        size_t                          tempCounter_  = 0;
        size_t                          labelCounter_ = 0;
        bool                            emitMoonComments_ = false;
        bool                            pendingDataWordAlign_ = false;
        std::unordered_map<size_t, std::string> sourceComments_;
        size_t                          lastEmittedSourceCommentLine_ = 0;

        static constexpr int CALL_FRAME_SIZE = 1024;
        void emitData(std::string line);
        auto emitDataDirectiveOnly(std::string_view directive) -> void;

        void collectLocals(ASTNode &body, FunctionContext &ctx);
        void collectParameters(ASTNode *paramList, FunctionContext &ctx);
        void registerVarDecl(ASTNode &varDecl, FunctionContext &ctx);

        void generateMain(ASTNode &node);

        void generateAssignment(ASTNode &node);
        void generateIf(ASTNode &node);
        void generateWhile(ASTNode &node);
        void generateReturn(ASTNode &node);

        void emitLoadFromExpr(ASTNode &node, std::string_view targetReg);
        void emitEvalBinary(ASTNode &node, std::string_view targetReg, std::string_view opInstr);
        void emitEvalBinaryFloat(ASTNode &node, std::string_view targetReg, std::string_view opInstr);
        void emitEvalRel(ASTNode &node, std::string_view targetReg, std::string_view opInstr);
        void emitLoadSymbol(std::string_view targetReg, std::string_view label);
        void emitStoreSymbol(std::string_view label, std::string_view sourceReg);
        void emitAddressOf(std::string_view targetReg, std::string_view label);
        void emitLoadImmediate(std::string_view targetReg, int64_t value);
        void emitWriteString(std::string_view sourceReg);
        void emitWriteIntReg(std::string_view valueReg);
        void emitWriteAggregate(ASTNode &node, std::string_view typeName, std::span<const int> dimensions);
        void emitWriteFloatValue(std::string_view addrReg);
        void emitCopyWords(std::string_view dstAddrReg, std::string_view srcAddrReg, size_t bytes);

        auto tryResolveVariable(std::string_view name) const -> const VariableInfo *;
        auto currentOwnerClass() const -> std::string_view;
        auto tryResolveClassMember(std::string_view className, std::string_view memberName) const -> const SymbolEntry *;
        auto elementSizeOfType(std::string_view typeName) const -> size_t;
        auto classSize(std::string_view className, std::unordered_set<std::string_view> &visited) const -> size_t;
        auto memberOffset(std::string_view className, std::string_view memberName) const -> std::optional<size_t>;
        auto memberEntry(std::string_view className, std::string_view memberName) const -> const SymbolEntry *;
        auto methodOwner(std::string_view className, std::string_view methodName) const -> std::optional<std::string>;
        auto classInheritsFrom(std::string_view candidateClass, std::string_view baseClass) const -> bool;
        auto isAssignableType(std::string_view expectedType, std::string_view actualType) const -> bool;
        static auto functionSignatureKey(const FunctionEntry &entry) -> std::string;
        static auto functionLabel(std::string_view ownerClass, const FunctionEntry &entry) -> std::string;
        static auto functionLabel(std::string_view ownerClass,
                                  std::string_view callableName,
                                  std::span<const ParameterEntry> parameters) -> std::string;
        auto inferExprType(ASTNode &node) const -> ResolvedType;
        auto callArgumentsMatch(std::span<const ParameterEntry> expectedParams, const ASTNode *argListNode) const -> bool;
        auto resolveFunctionCall(std::string_view callableName,
                                 const ASTNode *argListNode,
                                 std::optional<std::string_view> ownerClass = std::nullopt) const -> const FunctionEntry *;
        auto resolveMethodOwnerBySignature(std::string_view className,
                                           std::string_view methodName,
                                           std::string_view signatureKey) const -> std::optional<std::string>;
        auto resolveFunctionForDefinition(ASTNode &node,
                                          std::string_view ownerClass,
                                          std::string_view callableName,
                                          ASTNode *paramList,
                                          ASTNode *returnTypeNode) const -> const FunctionEntry *;
        auto classId(std::string_view className) -> int;
        auto emitDynamicMethodCall(std::string_view staticType,
                                   std::string_view methodName,
                                   const FunctionEntry &selectedMethod,
                                   std::string_view receiverAddrReg,
                                   std::string_view targetReg) -> bool;
        void emitInitObjectLocals(const FunctionContext &ctx);
        void emitInitObjectStorage(std::string_view objectType, std::string_view addrReg);
        auto addressOfObjectExpr(ASTNode &node, std::string_view targetReg, std::string &outType) -> bool;
        auto typeOfObjectExpr(ASTNode &node, std::string &outType) const -> bool;

        static auto arrayElementCount(const std::vector<int> &dimensions) -> size_t;
        auto linearizedArrayIndex(ASTNode &indexList, const std::vector<int> &dimensions, std::string_view targetReg) -> bool;
        auto isFloatExpr(ASTNode &node) const -> bool;
        auto isObjectExpr(ASTNode &node) const -> bool;
        static auto isScalarType(std::string_view typeName) -> bool;
        static auto isAggregateType(const ResolvedType &typeInfo) -> bool;
        auto makeStringLiteralLabel(std::string_view text) -> std::string;
        void emitWriteArrayValue(std::string_view elementType, std::span<const int> dimensions, std::string_view addrReg);
        void emitWriteObjectValue(std::string_view className, std::string_view addrReg);
        void emitWriteScalarValue(std::string_view typeName, std::string_view valueReg);
        void collectClassLayoutMembers(const ClassEntry *classInfo,
                                       std::unordered_set<std::string_view> &visited,
                                       std::vector<const SymbolEntry *> &outMembers) const;
        auto estimateMoonLoadBytes() const -> std::optional<size_t>;

        auto allocTemp() -> std::string;
        auto allocTempBytes(size_t bytes) -> std::string;

        static auto splitOperands(std::string_view sv) -> std::vector<std::string>;
        static auto firstConcreteSourceLine(ASTNode &node) -> size_t;
        static auto normalizeMoonTextLine(std::string_view raw) -> std::string;
        static auto normalizeMoonDataLine(std::string_view raw) -> std::string;
        static auto dataDirectiveOf(std::string_view line) -> std::string;
        static auto isSimpleExprNode(ASTNode &node) -> bool;

        static auto isAddressExpr(std::string_view label) -> bool;
        static auto readIntLiteral(std::string_view sv) -> std::optional<int64_t>;
        static auto readFloatLiteralParts(std::string_view sv) -> std::optional<std::pair<int64_t, int>>;

        [[nodiscard]] static auto endsWithReturn(ASTNode &node) -> bool;
};

#endif /* COMPILER_CODEGEN_CODEGENERATOR_HPP_ */
