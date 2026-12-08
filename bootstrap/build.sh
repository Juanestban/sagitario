#!/bin/sh
# Builds Sagitario from the seed with a C compiler alone (docs/adr/0067-bootstrap-from-the-seed.md):
# the seed of this host (docs/adr/0107-a-seed-per-host.md) is stage 0, which builds stage 1, which
# builds stage 2; stages 1 and 2 must generate the same C. Each stage links LLVM, which this script
# downloads or builds first (docs/adr/0131-llvm-in-the-toolchain.md). Writes `build/bin/sag` and
# `build/bin/nova`. Linux and macOS; on Windows, `build.ps1`.
set -eu

usage() {
  cat <<'EOF'
Usage: bootstrap/build.sh [--debug] [--install] [--update-seed] [--dist] [--build-llvm]

  --debug        Build stages 1 and 2 without optimizations; integer overflow panics
  --install      Copy sag and nova to ~/.sagitario/bin and add it to PATH
  --update-seed  Write the seed of every host and the runtime to bootstrap/
  --dist         Write the archive of a release for this system to build/dist/
  --build-llvm   Only build LLVM from the submodule llvm-project into build/llvm/
  --help         Show this message

The C compiler is SAG_CC, else cc. LLVM is the archive tools/llvm.lock names for this host,
downloaded into build/llvm/, else built from the submodule (CMake, Ninja, Python 3 and a C++
compiler); SAG_LLVM, the path of another llvm-config, replaces both.
EOF
}

mode=--release
install=0
update_seed=0
dist=0
build_llvm=0

for arg in "$@"; do
  case "$arg" in
    --debug) mode= ;;
    --install) install=1 ;;
    --update-seed) update_seed=1 ;;
    --dist) dist=1 ;;
    --build-llvm) build_llvm=1 ;;
    --help | -h) usage; exit 0 ;;
    *) printf 'error: unknown option `%s`\n\n' "$arg" >&2; usage >&2; exit 2 ;;
  esac
done

if [ "$dist" = 1 ] && [ -z "$mode" ]; then
  printf 'error: `--dist` builds a release; it does not take `--debug`\n' >&2
  exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

# Git Bash and other POSIX layers on Windows, where executables end in `.exe`.
exe=
case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*) exe=.exe ;;
esac

SAG_CC=${SAG_CC:-cc}
export SAG_CC

# The seed of this host: the C the compiler generates for itself depends on the system
# (docs/adr/0107-a-seed-per-host.md, Q767).
hosts="windows-x86_64 linux-x86_64 linux-aarch64 macos-aarch64 macos-x86_64"

case "$(uname -s)" in
  Linux) host_os=linux ;;
  Darwin) host_os=macos ;;
  MINGW* | MSYS* | CYGWIN*) host_os=windows ;;
  *) host_os=$(uname -s) ;;
esac

case "$(uname -m)" in
  x86_64 | amd64) host_arch=x86_64 ;;
  aarch64 | arm64) host_arch=aarch64 ;;
  *) host_arch=$(uname -m) ;;
esac

host="$host_os-$host_arch"
seed="bootstrap/seed/$host"

if [ ! -f "$seed/sag.c" ]; then
  printf 'error: there is no seed for this host, `%s`; the hosts with one are %s\n' "$host" "$hosts" >&2
  exit 1
fi

step() {
  printf '==> %s\n' "$1"
}

# Fails if a check of `file` reports anything: the compiler, Nova and the harness have no
# warnings.
check_clean() {
  report=$(build/bin/sag$exe check "$1" 2>&1) || { printf '%s\n' "$report" >&2; exit 1; }

  if [ -n "$report" ]; then
    printf '%s\n' "$report" >&2
    printf 'error: `%s` has warnings\n' "$1" >&2
    exit 1
  fi
}

# LLVM (docs/adr/0131-llvm-in-the-toolchain.md): the static libraries, headers and `llvm-config`
# of the submodule's commit, in `build/llvm/`, with the commit in `build/llvm/commit`.
lock=tools/llvm.lock
locked_commit=$(sed -n 's/^commit //p' "$lock")
# Without git (a source archive), the commit of the lock.
commit=$(git rev-parse HEAD:llvm-project 2>/dev/null || printf '%s' "$locked_commit")

# Builds LLVM from the submodule (Q905): only what `sag` links, without optional dependencies.
build_llvm() {
  if [ ! -f llvm-project/llvm/CMakeLists.txt ]; then
    printf 'error: the submodule `llvm-project` is missing: run `git submodule update --init --depth 1 llvm-project`\n' >&2
    exit 1
  fi

  step "LLVM: build the submodule (about an hour)"
  rm -rf build/llvm
  cmake -S llvm-project/llvm -B build/llvm-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_INSTALL_PREFIX=$root/build/llvm" -DLLVM_TARGETS_TO_BUILD=all -DLLVM_ENABLE_PROJECTS= \
    -DLLVM_ENABLE_ASSERTIONS=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF \
    -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_LIBPFM=OFF \
    -DLLVM_ENABLE_Z3_SOLVER=OFF -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
    -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
    "-DLLVM_DISTRIBUTION_COMPONENTS=llvm-headers;llvm-libraries;llvm-config"
  ninja -C build/llvm-build install-distribution
}

# Downloads the archive of this host that CI built for the commit (Q906, Q907), or fails if the
# lock has none.
download_llvm() {
  [ "$commit" = "$locked_commit" ] || return 1
  expected=$(awk -v host="$host" '$1 == host { print $2 }' "$lock")
  [ -n "$expected" ] || return 1

  archive="build/llvm-$host.tar.gz"
  short=$(printf '%s' "$commit" | cut -c 1-12)

  step "LLVM: download the archive of $host"
  mkdir -p build
  curl --proto =https -fSL -o "$archive" \
    "https://github.com/Juanestban/sagitario/releases/download/llvm-$short/llvm-$host.tar.gz"
  actual=$( (sha256sum "$archive" 2>/dev/null || shasum -a 256 "$archive") | cut -d ' ' -f 1)

  if [ "$actual" != "$expected" ]; then
    printf 'error: %s has the SHA-256 %s, not the %s of %s\n' "$archive" "$actual" "$expected" "$lock" >&2
    exit 1
  fi

  rm -rf build/llvm
  tar -xzf "$archive" -C build
  rm -f "$archive"
}

if [ "$build_llvm" = 1 ]; then
  build_llvm
  step "done: build/llvm"
  exit 0
fi

if [ -n "${SAG_LLVM:-}" ]; then
  llvm_config=$SAG_LLVM
else
  llvm_config=build/llvm/bin/llvm-config$exe

  if [ "$(cat build/llvm/commit 2>/dev/null || true)" != "$commit" ]; then
    download_llvm || build_llvm
    printf '%s\n' "$commit" > build/llvm/commit
  fi
fi

step "LLVM $("$llvm_config" --version), from $llvm_config"
llvm_libdir=$("$llvm_config" --libdir)
# The libraries of LLVM, its system libraries and the C++ standard library (Q910): libc++ on macOS,
# libstdc++ on Linux.
llvm_libs="$("$llvm_config" --link-static --libs all)"

# Without libm, which this script and `sag` link already.
for lib in $("$llvm_config" --link-static --system-libs); do
  [ "$lib" = -lm ] || llvm_libs="$llvm_libs $lib"
done

case "$(uname -s)" in
  Darwin) llvm_libs="$llvm_libs -lc++" ;;
  *) llvm_libs="$llvm_libs -lstdc++" ;;
esac

# The same, as options of `sag build`.
# shortcut: unquoted below, so a path with spaces in `llvm_libdir` breaks; quote it if it matters.
sag_llvm="--link-search $llvm_libdir"
for lib in $llvm_libs; do
  sag_llvm="$sag_llvm --link-lib ${lib#-l}"
done

rm -rf build/stage0 build/stage1
mkdir -p build/stage0 build/stage1 build/bin

# What `sag` links: libm outside Windows, and on Windows the stack of Linux and macOS.
if [ -z "$exe" ]; then
  link=-lm
else
  case "$("$SAG_CC" -dumpmachine 2>/dev/null || true)" in
    *mingw* | *gnu*) link=-Wl,--stack,8388608 ;;
    *) link=-Wl,/STACK:8388608 ;;
  esac
fi

step "stage 0: the seed, with $SAG_CC"
# The units of the FFI are translation units of their own, as `sag` compiles them. They declare the
# C library's functions without its headers, which clang asks for those that take a `FILE`
# (`fwrite`, `fread`): its own declarations of them are left out.
ffi_objects=""
for unit in sag_ffi sag_std_ffi; do
  if [ -f "$seed/$unit.c" ]; then
    "$SAG_CC" -std=c11 -pedantic-errors -O2 -fno-builtin -c "$seed/$unit.c" -o "build/stage0/$unit.o"
    ffi_objects="$ffi_objects build/stage0/$unit.o"
  fi
done

# The flags `sag` uses for the generated C in release mode.
"$SAG_CC" -std=c11 -pedantic-errors -O2 -DSAG_RELEASE -I bootstrap -o build/stage0/sag$exe \
  "$seed/sag.c" $ffi_objects $link -L"$llvm_libdir" $llvm_libs

step "stage 1"
build/stage0/sag$exe build $mode compiler/src/main.sag --output build/stage1/sag$exe $sag_llvm

step "stage 2"
build/stage1/sag$exe build $mode compiler/src/main.sag --output build/bin/sag$exe $sag_llvm

step "fixed point: stages 1 and 2 generate the same C"
build/stage1/sag$exe check --dump=c compiler/src/main.sag > build/stage1/sag.c
build/bin/sag$exe check --dump=c compiler/src/main.sag > build/sag.c

if ! cmp -s build/stage1/sag.c build/sag.c; then
  printf 'error: stages 1 and 2 generate different C for the compiler (build/stage1/sag.c, build/sag.c)\n' >&2
  exit 1
fi

# A seed generated on another machine is the one this host generates (Q768).
build/bin/sag$exe check --dump=c --seed-host "$host" compiler/src/main.sag > build/seed-host.c

if ! cmp -s build/seed-host.c build/sag.c; then
  printf 'error: `--seed-host %s` generates other C than stage 2 on this host (build/seed-host.c, build/sag.c)\n' "$host" >&2
  exit 1
fi

step "no warnings in the compiler, Nova and the harness"
check_clean compiler/src/main.sag
check_clean compiler/src/nova_main.sag
check_clean tests/harness/main.sag

step "nova"
build/bin/sag$exe build $mode compiler/src/nova_main.sag --output build/bin/nova$exe

if [ "$update_seed" = 1 ]; then
  step "update the seeds: $hosts"
  for target in $hosts; do
    dir="bootstrap/seed/$target"

    build/bin/sag$exe check --dump=c --seed-host "$target" compiler/src/main.sag > "build/seed-$target.c"
    mkdir -p "$dir"
    rm -f "$dir/sag.c" "$dir/sag_ffi.c" "$dir/sag_std_ffi.c"
    # `--dump=c` gives the program, then each unit of the FFI after its marker line.
    awk -v dir="$dir" '
      BEGIN { out = dir "/sag.c"; printf "" > out }
      $0 == "/* ---- sag_ffi.c ---- */" { out = dir "/sag_ffi.c"; next }
      $0 == "/* ---- sag_std_ffi.c ---- */" { out = dir "/sag_std_ffi.c"; next }
      { print > out }
    ' "build/seed-$target.c"
  done

  cp runtime/sagitario_runtime.h bootstrap/
fi

if [ "$install" = 1 ]; then
  if [ -n "$exe" ]; then
    printf 'error: on Windows, install with `bootstrap/build.ps1 --install`\n' >&2
    exit 1
  fi

  bin="$HOME/.sagitario/bin"

  step "install to $bin"
  mkdir -p "$bin"
  # A new file instead of overwriting: a running `sag` keeps its own.
  for tool in sag nova; do
    cp build/bin/$tool "$bin/$tool.new"
    mv -f "$bin/$tool.new" "$bin/$tool"
  done

  line='export PATH="$HOME/.sagitario/bin:$PATH"'
  profiles="$HOME/.profile"

  if [ "$(uname -s)" = Darwin ]; then
    profiles="$profiles $HOME/.zshrc"
  fi

  for profile in $profiles; do
    if ! grep -qs '\.sagitario/bin' "$profile"; then
      printf '\n# Sagitario\n%s\n' "$line" >> "$profile"
      printf 'added %s to PATH in %s\n' "$bin" "$profile"
    fi
  done

  case ":$PATH:" in
    *":$bin:"*) ;;
    *) printf 'open a new terminal (or log in again) to use sag and nova\n' ;;
  esac
fi

if [ "$dist" = 1 ]; then
  # The archive of a release (docs/adr/0068-releases-and-distribution.md): `sag` and `nova` in
  # `bin/`, with the licenses and the README, named after the version and the host.
  case "$(uname -s)" in
    Linux) system=unknown-linux-gnu ;;
    Darwin) system=apple-darwin ;;
    *) printf 'error: on Windows, write the archive with `bootstrap/build.ps1 --dist`\n' >&2; exit 1 ;;
  esac

  case "$(uname -m)" in
    x86_64 | amd64) arch=x86_64 ;;
    aarch64 | arm64) arch=aarch64 ;;
    *) printf 'error: releases are built for x86-64 and AArch64, not `%s`\n' "$(uname -m)" >&2; exit 1 ;;
  esac

  version=$(build/bin/sag --version | cut -d ' ' -f 2)
  name="sagitario-$version-$arch-$system"

  step "archive build/dist/$name.tar.gz"
  rm -rf build/dist
  mkdir -p "build/dist/$name/bin"
  cp build/bin/sag build/bin/nova "build/dist/$name/bin/"
  cp LICENSE-MIT LICENSE-APACHE README.md "build/dist/$name/"
  tar -czf "build/dist/$name.tar.gz" -C build/dist "$name"
fi

step "done: build/bin/sag$exe and build/bin/nova$exe"
