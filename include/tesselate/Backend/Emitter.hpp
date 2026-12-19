#ifndef TESSELATE_BACKEND_EMITTER_HPP
#define TESSELATE_BACKEND_EMITTER_HPP

#include <filesystem>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <memory>
#include <mlir/IR/BuiltinOps.h>
#include <string>

namespace tesselate
{

[[nodiscard]] auto translateToLLVMIR(mlir::ModuleOp module, llvm::LLVMContext& context)
    -> std::unique_ptr<llvm::Module>;

void optimize(llvm::Module& module, int level);

[[nodiscard]] auto
writeObjectFile(llvm::Module& module, const std::filesystem::path& path, std::string& error)
    -> bool;

[[nodiscard]] auto linkExecutable(
    const std::filesystem::path& object, const std::filesystem::path& output, std::string& error
) -> bool;

} // namespace tesselate

#endif // TESSELATE_BACKEND_EMITTER_HPP
