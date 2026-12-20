#!/usr/bin/env bash

set -euo pipefail

readonly ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly BUILD_ROOT="${ROOT_DIR}/build"
readonly CACHE_ROOT="${ROOT_DIR}/.cache"
readonly PRESETS=(release debug sanitizers)
readonly LINT_PRESET="debug"
readonly SOURCE_DIRS=(include src tools)

preset="release"
clean=false
command=""
declare -a extra=()

usage()
{
    cat <<'USAGE'
Usage: ./build.sh [options] <command> [-- <CMake options>]

Commands:
  all            Configure and build
  configure      Configure a build directory
  build          Build, configuring first if needed, and link ./tesselate to the compiler
  test           Build and run the tests
  fuzz           Run mutated test programs through the sanitizers build
                 (fuzz --count N --seed S, failures go to build/fuzz)
  format         Format C++ files
  check-format   Report unformatted C++ files without changing them
  lint           Run clang-tidy, then check-format (lint --fix applies both fixes)
  fix            Same as lint --fix
  clean          Remove the build directories and ./tesselate (keeps .cache)

Options:
  --preset PRESET   release, debug or sanitizers (default: release)
  --clean           Remove the preset's build directory first
  -h, --help        Show this help

Environment:
  CCACHE_DIR
  CLANG_TIDY     clang-tidy binary for lint (default: clang-tidy)
USAGE
}

error()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

require_commands()
{
    local tool
    for tool in "$@"; do
        command -v "$tool" >/dev/null 2>&1 || error "required command '$tool' is not installed"
    done
}

run()
{
    printf '+'
    printf ' %q' "$@"
    printf '\n'
    "$@"
}

parse_args()
{
    while (($#)); do
        case "$1" in
            -h|--help)
                usage
                exit 0
                ;;
            --preset)
                (($# >= 2)) || error "--preset requires one of: ${PRESETS[*]}"
                preset="$2"
                shift
                ;;
            --preset=*)
                preset="${1#*=}"
                ;;
            --clean)
                clean=true
                ;;
            --)
                shift
                extra+=("$@")
                break
                ;;
            all|configure|build|test|fuzz|format|check-format|lint|fix|clean)
                [[ -z "$command" ]] || error "only one command may be specified"
                command="$1"
                ;;
            *)
                [[ -n "$command" ]] || error "unknown command or option '$1'"
                extra+=("$1")
                ;;
        esac
        shift
    done
    [[ -n "$command" ]] || {
        usage
        exit 0
    }
    [[ " ${PRESETS[*]} " == *" $preset "* ]] || error "unknown preset '$preset' (choose: ${PRESETS[*]})"
}

configure()
{
    "$clean" && run rm -rf "$BUILD_ROOT/$preset"
    (cd "$ROOT_DIR" && run cmake --preset "$preset" "${extra[@]}")
}

compile()
{
    [[ -f "$BUILD_ROOT/$preset/build.ninja" ]] || configure
    (cd "$ROOT_DIR" && run cmake --build --preset "$preset")
}

build()
{
    compile
    run ln -sfn "build/$preset/tesselate" "$ROOT_DIR/tesselate"
}

fuzz()
{
    local -a arguments=("${extra[@]}")
    extra=()
    preset="sanitizers"
    compile
    (cd "$ROOT_DIR" && run python3 tests/fuzz.py "$BUILD_ROOT/$preset" tests/programs "${arguments[@]}")
}

run_tests()
{
    build
    (cd "$ROOT_DIR" && run ctest --preset "$preset")
}

collect_sources()
{
    local -n collected="$1"
    local file
    while IFS= read -r -d '' file; do collected+=("$file"); done < <(
        cd "$ROOT_DIR" && find "${SOURCE_DIRS[@]}" -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0
    )
}

format_sources()
{
    local -a sources=()
    collect_sources sources
    (cd "$ROOT_DIR" && run clang-format -i "${sources[@]}")
}

check_format()
{
    local -a sources=()
    collect_sources sources
    (cd "$ROOT_DIR" && run clang-format --dry-run --Werror "${sources[@]}")
}

lint()
{
    local apply_fixes=false
    [[ "${1:-}" == --fix ]] && apply_fixes=true
    preset="$LINT_PRESET"
    [[ -f "$BUILD_ROOT/$preset/compile_commands.json" ]] || configure
    local -a options=(
        run-clang-tidy -quiet
        -p "$BUILD_ROOT/$preset"
        "-header-filter=^$ROOT_DIR/(include|src|tools)/.*"
    )
    [[ -n "${CLANG_TIDY:-}" ]] && options+=(-clang-tidy-binary "$CLANG_TIDY")
    "$apply_fixes" && options+=(-fix '-warnings-as-errors=-*')
    [[ -t 1 ]] && options+=(-use-color=1)
    local status=0
    run "${options[@]}" "^$ROOT_DIR/(src|tools)/.*" || status=1
    if "$apply_fixes"; then
        format_sources || status=1
    else
        check_format || status=1
    fi
    return "$status"
}

dispatch()
{
    case "$command" in
        all) configure; build ;;
        configure) configure ;;
        build) build ;;
        test) run_tests ;;
        fuzz) fuzz ;;
        format) format_sources ;;
        check-format) check_format ;;
        lint) lint ;;
        fix) lint --fix ;;
        clean) run rm -rf "$BUILD_ROOT" "$ROOT_DIR/tesselate" ;;
    esac
}

parse_args "$@"
export CCACHE_DIR="${CCACHE_DIR:-$CACHE_ROOT/ccache}"
case "$command" in
    clean) ;;
    format|check-format) require_commands clang-format ;;
    lint|fix) require_commands cmake ninja run-clang-tidy clang-format ;;
    test) require_commands cmake ninja ctest ;;
    fuzz) require_commands cmake ninja python3 ;;
    *) require_commands cmake ninja ;;
esac
dispatch
