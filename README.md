# Tesselate

A small object-oriented language that compiles to native executables through MLIR and LLVM.

```
class Shape {
    pub fn area() -> float {
        return 0.0;
    }
}

class Square : Shape {
    pub side: float;

    pub fn area() -> float {
        return side * side;
    }
}

fn describe(shape: Shape) {
    print(shape.area());
}

fn main() {
    let square: Square;

    square.side = 1.5;
    describe(square);
    print(square);
}
```

```
$ tesselate shapes.tsl && ./shapes
2.25
Square{side=1.5}
```

The [walkthrough page](https://augustin-grosnon.github.io/tesselate/) shows the output of every stage on these programs, linked line by line to the source, and what the language server answers on them.

## Language

- `int` (64-bit, wraps on overflow) and `float` (double), fixed-size arrays with any number of dimensions.
- Classes with fields and methods, multiple inheritance, and dynamic dispatch through object parameters and inside methods.
- Overloaded functions and methods.
- `&&` and `||` short-circuit. `return;` leaves a function that returns nothing.
- Modules. `import geometry.shapes;` reads `geometry/shapes.tsl` next to the importing file and brings in what it declares, including what it imports itself.
- Objects are values. Assignment copies them, and a derived object assigned to a base variable is sliced. Objects and arrays are passed by reference.
- `print` writes numbers, arrays and objects. `read` reads numbers. Out-of-bounds indexes, division by zero and invalid input stop the program with exit code 84.

## How it works

1. A hand-written lexer and a recursive descent parser with error recovery build the AST.
2. Semantic analysis fills the symbol tables, checks types, overloads, inheritance and access, and resolves every call, field and expression type.
3. Each module is lowered to MLIR on its own, with the `func`, `arith` and `cf` dialects for code, the LLVM dialect for memory, and a `tsl` dialect for what the language adds.
4. The linker merges the modules. A pass then lowers `tsl` with the whole class hierarchy known, and the standard passes reach the LLVM dialect, LLVM IR, an object file, and an executable linked with a small C runtime. In a program with `main`, every other function is internal, so the optimizer removes the ones it inlined or never calls.

The `tsl` dialect holds each class as a symbol with its layout, fields and resolved methods. Class ids are assigned when `tsl` is lowered, so modules compiled apart agree on them. `tsl.field_addr` gives the address of a field through a reference. When subclasses place the field at different offsets, which multiple inheritance causes, it picks the offset from the class id stored in the object. `tsl.dispatch` calls a method through a reference, through one dispatcher per method that switches on the class id.

```
tsl.class @Square {ancestors = [@Shape], fields = ["Square.side"],
                   layout = !llvm.struct<(i64, f64)>,
                   methods = {"area()" = @"Square.area()"}}

func.func @"describe(Shape)"(%arg0: !llvm.ptr) {
  %0 = tsl.dispatch @Shape, "area()"(%arg0) : (!llvm.ptr) -> f64
  tsl.write %0 : f64
  tsl.newline
  return
}
```

## Build

Requires Clang 22, CMake 3.25, Ninja, the LLVM 22 and MLIR 22 development packages, and Python 3 for the tests. On Fedora:

```sh
sudo dnf install clang llvm-devel mlir-devel cmake ninja-build
./build.sh all
./build.sh test
cmake --install build/release --prefix ~/.local
```

`./build.sh` also formats (`format`), lints (`lint`, `fix`) and builds with sanitizers (`--preset sanitizers`). `CLANG_TIDY` picks another clang-tidy for `lint`, such as the one matching your editor's clangd.

## Use

```sh
./tesselate program.tsl -o program
```

A program built from `main.tsl` includes every module it imports. Modules can also be compiled apart and linked later.

```sh
./tesselate -c geometry/shapes.tsl
./tesselate -c main.tsl
./tesselate main.tslo shapes.tslo -o program
```

| Option | Effect |
| --- | --- |
| `-o <path>` | Output file |
| `-c` | Compile each source file to a module (`.tslo`) without linking |
| `--emit=<kind>` | `exe` (default), `obj`, `llvm`, `mlir`, `llvm-mlir`, `tokens`, `ast`, `ast-dot`, `symbols`, or `all` to keep every stage in files next to the output |
| `-O0` to `-O3` | Optimization level, `-O2` by default |
| `-g` | Keep source locations in the MLIR and LLVM IR stages, and debug info for gdb or lldb in the program |
| `-Wall` | Also warn about overloading, overriding and shadowing |
| `-w` | Hide warnings |

Errors are reported as `file:line:column: error: message`, and the compiler then exits with code 84.

To debug a program, build it with `-g -O0` and run it under gdb:

```sh
tesselate -g -O0 prog.tsl -o prog
gdb ./prog
```

gdb sees the `.tsl` lines, functions, parameters and locals, with arrays and objects printed by field. Methods appear as `Class::method`, and fields are in scope inside them.

`python3 docs/generate.py` rebuilds the data of the walkthrough page from the release build.

`tsl-opt` runs the `tsl` dialect verifiers and the `lower-tsl` pass on MLIR files, like `mlir-opt`.

`tesselate-lsp` is a language server over stdio. It answers from the compiler's own analysis, so completion after `.` lists the members of the receiver's real type, inherited ones included. It also gives hover with reference counts, signature help, go to definition, references and rename across imported files and the workspace, document and workspace symbols, semantic highlighting, call and type hierarchies, implementations of overridden methods, parameter name hints, code lenses with reference counts, folding, quick fixes for misspelled or undeclared names, and extract to variable or function. Any editor with an LSP client can run it. The [VS Code extension](editors/vscode) starts it from `build/release`, from `tesselate.serverPath` or from `PATH`.

## Tests

`tests/programs` holds 86 programs with their expected output and 20 invalid programs with their expected diagnostics. Single files are built with `--emit=all`, so every stage is written. Each folder is a program of several modules, built from source and again from modules compiled apart. `tests/lsp` holds programs whose header lists requests and the answers the language server must give. `tests/lsp.py` sends them over JSON-RPC and also checks that the server agrees with the compiler on every program. ctest compiles the VS Code extension once its packages are installed. `tests/dialect` checks the dialect verifiers and the lowering with FileCheck. `./build.sh test` runs them all. `./build.sh fuzz` runs mutated copies of the programs through the compiler and the language server built with sanitizers, and saves each one that crashes, hangs or hits an internal error in `build/fuzz`.

## Credit

The front end began as my project for COMP 442, Compiler Design, taught by Joey Paquet at Concordia University, in winter 2026. Since then the language has a new syntax and a rewritten parser, and the course's target virtual machine was replaced with MLIR and LLVM.

## License

[MIT](LICENSE)
