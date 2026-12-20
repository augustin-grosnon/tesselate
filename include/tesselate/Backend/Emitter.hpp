#ifndef TESSELATE_BACKEND_EMITTER_HPP
#define TESSELATE_BACKEND_EMITTER_HPP

#include <filesystem>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Target/TargetMachine.h>
#include <memory>
#include <mlir/IR/BuiltinOps.h>
#include <optional>
#include <string>

namespace tesselate
{

[[nodiscard]] auto translateToLLVMIR(mlir::ModuleOp module, llvm::LLVMContext& context)
    -> std::unique_ptr<llvm::Module>;

class HostTarget
{
public:

    [[nodiscard]] static auto create(std::string& error) -> std::unique_ptr<HostTarget>;

    void configure(llvm::Module& module) const;
    void optimize(llvm::Module& module, int level) const;
    [[nodiscard]] auto writeObjectFile(
        llvm::Module& module, const std::filesystem::path& path, std::string& error
    ) const -> bool;

private:

    explicit HostTarget(std::unique_ptr<llvm::TargetMachine> machine);

    std::unique_ptr<llvm::TargetMachine> machine_;
};

[[nodiscard]] auto findRuntimeLibrary(const std::filesystem::path& compiler)
    -> std::optional<std::filesystem::path>;

[[nodiscard]] auto linkExecutable(
    const std::filesystem::path& object,
    const std::filesystem::path& runtime,
    const std::filesystem::path& output,
    std::string& error
) -> bool;

} // namespace tesselate

#endif // TESSELATE_BACKEND_EMITTER_HPP
