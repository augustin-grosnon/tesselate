#include "tesselate/Backend/Emitter.hpp"

#include <filesystem>
#include <llvm/Analysis/CGSCCPassManager.h>
#include <llvm/Analysis/LoopAnalysisManager.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PassManager.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Passes/OptimizationLevel.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/CodeGen.h>
#include <llvm/Support/ErrorOr.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Program.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>
#include <memory>
#include <mlir/IR/BuiltinOps.h>
#include <mlir/Target/LLVMIR/Dialect/Builtin/BuiltinToLLVMIRTranslation.h>
#include <mlir/Target/LLVMIR/Dialect/LLVMIR/LLVMToLLVMIRTranslation.h>
#include <mlir/Target/LLVMIR/Export.h>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace tesselate
{

auto translateToLLVMIR(
    mlir::ModuleOp module, llvm::LLVMContext& context
) -> std::unique_ptr<llvm::Module>
{
    mlir::registerBuiltinDialectTranslation(*module.getContext());
    mlir::registerLLVMDialectTranslation(*module.getContext());
    return mlir::translateModuleToLLVMIR(module, context, "tesselate");
}

HostTarget::HostTarget(
    std::unique_ptr<llvm::TargetMachine> machine
)
    : machine_(std::move(machine))
{
}

auto HostTarget::create(
    std::string& error
) -> std::unique_ptr<HostTarget>
{
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    const llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (target == nullptr)
    {
        return nullptr;
    }
    std::unique_ptr<llvm::TargetMachine> machine(
        target->createTargetMachine(triple, "generic", "", llvm::TargetOptions{}, llvm::Reloc::PIC_)
    );
    if (machine == nullptr)
    {
        error = "no target machine for " + triple.str();
        return nullptr;
    }
    return std::unique_ptr<HostTarget>(new HostTarget(std::move(machine)));
}

void HostTarget::configure(
    llvm::Module& module
) const
{
    module.setTargetTriple(machine_->getTargetTriple());
    module.setDataLayout(machine_->createDataLayout());
}

void HostTarget::optimize(
    llvm::Module& module, int level
) const
{
    switch (level)
    {
    case 0:
        machine_->setOptLevel(llvm::CodeGenOptLevel::None);
        break;
    case 1:
        machine_->setOptLevel(llvm::CodeGenOptLevel::Less);
        break;
    case 2:
        machine_->setOptLevel(llvm::CodeGenOptLevel::Default);
        break;
    default:
        machine_->setOptLevel(llvm::CodeGenOptLevel::Aggressive);
        break;
    }
    llvm::LoopAnalysisManager loops;
    llvm::FunctionAnalysisManager functions;
    llvm::CGSCCAnalysisManager graphs;
    llvm::ModuleAnalysisManager modules;
    llvm::PassBuilder builder(machine_.get());
    builder.registerModuleAnalyses(modules);
    builder.registerCGSCCAnalyses(graphs);
    builder.registerFunctionAnalyses(functions);
    builder.registerLoopAnalyses(loops);
    builder.crossRegisterProxies(loops, functions, graphs, modules);
    if (level == 0)
    {
        builder.buildO0DefaultPipeline(llvm::OptimizationLevel::O0).run(module, modules);
        return;
    }
    llvm::OptimizationLevel optimization = llvm::OptimizationLevel::O3;
    if (level == 1)
    {
        optimization = llvm::OptimizationLevel::O1;
    }
    else if (level == 2)
    {
        optimization = llvm::OptimizationLevel::O2;
    }
    llvm::ModulePassManager passes = builder.buildPerModuleDefaultPipeline(optimization);
    passes.run(module, modules);
}

auto HostTarget::writeObjectFile(
    llvm::Module& module, const std::filesystem::path& path, std::string& error
) const -> bool
{
    std::error_code code;
    llvm::raw_fd_ostream out(path.string(), code, llvm::sys::fs::OF_None);
    if (code)
    {
        error = code.message();
        return false;
    }
    llvm::legacy::PassManager passes;
    if (machine_->addPassesToEmitFile(passes, out, nullptr, llvm::CodeGenFileType::ObjectFile))
    {
        error = "the target cannot emit object files";
        return false;
    }
    passes.run(module);
    out.flush();
    return true;
}

auto findRuntimeLibrary(
    const std::filesystem::path& compiler
) -> std::optional<std::filesystem::path>
{
    constexpr const char* name = "libtesselate_runtime.a";
    const std::filesystem::path directory = compiler.parent_path();
    for (const std::filesystem::path& candidate :
         {directory / name, directory.parent_path() / "lib" / name})
    {
        std::error_code ignored;
        if (std::filesystem::is_regular_file(candidate, ignored))
        {
            return candidate;
        }
    }
    return std::nullopt;
}

auto linkExecutable(
    const std::filesystem::path& object,
    const std::filesystem::path& runtime,
    const std::filesystem::path& output,
    std::string& error
) -> bool
{
    const llvm::ErrorOr<std::string> linker = llvm::sys::findProgramByName("cc");
    if (!linker)
    {
        error = "no C compiler named 'cc' to link with";
        return false;
    }
    const std::vector<std::string> arguments{
        *linker,
        object.string(),
        runtime.string(),
        "-lm",
        "-o",
        output.string(),
    };
    const std::vector<llvm::StringRef> references(arguments.begin(), arguments.end());
    if (llvm::sys::ExecuteAndWait(*linker, references, std::nullopt, {}, 0, 0, &error) != 0)
    {
        if (error.empty())
        {
            error = "linking failed";
        }
        return false;
    }
    return true;
}

} // namespace tesselate
