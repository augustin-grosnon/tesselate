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
#include <vector>

namespace tesselate
{

namespace
{

auto hostMachine(
    std::string& error
) -> std::unique_ptr<llvm::TargetMachine>
{
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    const llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (target == nullptr)
    {
        return nullptr;
    }
    return std::unique_ptr<llvm::TargetMachine>(
        target->createTargetMachine(triple, "generic", "", llvm::TargetOptions{}, llvm::Reloc::PIC_)
    );
}

} // namespace

auto translateToLLVMIR(
    mlir::ModuleOp module, llvm::LLVMContext& context
) -> std::unique_ptr<llvm::Module>
{
    mlir::registerBuiltinDialectTranslation(*module.getContext());
    mlir::registerLLVMDialectTranslation(*module.getContext());
    return mlir::translateModuleToLLVMIR(module, context, "tesselate");
}

void optimize(
    llvm::Module& module, int level
)
{
    if (level == 0)
    {
        return;
    }
    std::string error;
    const std::unique_ptr<llvm::TargetMachine> machine = hostMachine(error);
    llvm::LoopAnalysisManager loops;
    llvm::FunctionAnalysisManager functions;
    llvm::CGSCCAnalysisManager graphs;
    llvm::ModuleAnalysisManager modules;
    llvm::PassBuilder builder(machine.get());
    builder.registerModuleAnalyses(modules);
    builder.registerCGSCCAnalyses(graphs);
    builder.registerFunctionAnalyses(functions);
    builder.registerLoopAnalyses(loops);
    builder.crossRegisterProxies(loops, functions, graphs, modules);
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

auto writeObjectFile(
    llvm::Module& module, const std::filesystem::path& path, std::string& error
) -> bool
{
    const std::unique_ptr<llvm::TargetMachine> machine = hostMachine(error);
    if (machine == nullptr)
    {
        return false;
    }
    module.setTargetTriple(machine->getTargetTriple());
    module.setDataLayout(machine->createDataLayout());

    std::error_code code;
    llvm::raw_fd_ostream out(path.string(), code, llvm::sys::fs::OF_None);
    if (code)
    {
        error = code.message();
        return false;
    }
    llvm::legacy::PassManager passes;
    if (machine->addPassesToEmitFile(passes, out, nullptr, llvm::CodeGenFileType::ObjectFile))
    {
        error = "the target cannot emit object files";
        return false;
    }
    passes.run(module);
    out.flush();
    return true;
}

auto linkExecutable(
    const std::filesystem::path& object, const std::filesystem::path& output, std::string& error
) -> bool
{
    const llvm::ErrorOr<std::string> linker = llvm::sys::findProgramByName("cc");
    if (!linker)
    {
        error = "no C compiler named 'cc' to link with";
        return false;
    }
    const std::vector<std::string> arguments{
        *linker, object.string(), TESSELATE_RUNTIME_LIBRARY, "-lm", "-o", output.string()};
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
