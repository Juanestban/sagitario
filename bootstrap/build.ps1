# Builds Sagitario from the seed with a C compiler alone (docs/adr/0067-bootstrap-from-the-seed.md):
# the seed of this host (docs/adr/0107-a-seed-per-host.md) is stage 0, which builds stage 1, which
# builds stage 2; stages 1 and 2 must generate the same C. Each stage links LLVM, which this script
# downloads or builds first (docs/adr/0131-llvm-in-the-toolchain.md). Writes `build\bin\sag.exe`
# and `build\bin\nova.exe`. Windows; elsewhere, `build.sh`.

$ErrorActionPreference = 'Stop'

$usage = @'
Usage: bootstrap\build.ps1 [--debug] [--install] [--update-seed] [--dist] [--build-llvm]

  --debug        Build stages 1 and 2 without optimizations; integer overflow panics
  --install      Copy sag and nova to %USERPROFILE%\.sagitario\bin and add it to PATH
  --update-seed  Write the seed of every host and the runtime to bootstrap\
  --dist         Write the archive of a release for this system to build\dist\
  --build-llvm   Only build LLVM from the submodule llvm-project into build\llvm\
  --help         Show this message

The C compiler is SAG_CC, else clang. LLVM is the archive tools\llvm.lock names for this host,
downloaded into build\llvm\, else built from the submodule (CMake, Ninja, Python 3 and clang-cl,
in a Developer Command Prompt); SAG_LLVM, the path of another llvm-config.exe, replaces both.
'@

$mode = @('--release')
$install = $false
$updateSeed = $false
$dist = $false
$buildLlvm = $false

foreach ($arg in $args) {
  switch ($arg) {
    '--debug' { $mode = @() }
    '--install' { $install = $true }
    '--update-seed' { $updateSeed = $true }
    '--dist' { $dist = $true }
    '--build-llvm' { $buildLlvm = $true }
    { $_ -eq '--help' -or $_ -eq '-h' } { Write-Output $usage; exit 0 }
    default { [Console]::Error.WriteLine("error: unknown option ``$arg```n`n$usage"); exit 2 }
  }
}

if ($dist -and $mode.Count -eq 0) {
  [Console]::Error.WriteLine('error: `--dist` builds a release; it does not take `--debug`')
  exit 2
}

if ($dist -and $env:PROCESSOR_ARCHITECTURE -ne 'AMD64') {
  [Console]::Error.WriteLine("error: releases for Windows are built for x86-64, not ``$env:PROCESSOR_ARCHITECTURE``")
  exit 1
}

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not $env:SAG_CC) {
  $env:SAG_CC = 'clang'
}

$cc = $env:SAG_CC

function Step($text) {
  Write-Output "==> $text"
}

# Runs a program and stops the script if it fails.
function Invoke($program, [string[]]$arguments) {
  & $program @arguments

  if ($LASTEXITCODE -ne 0) {
    [Console]::Error.WriteLine("error: ``$program`` failed with exit code $LASTEXITCODE")
    exit 1
  }
}

# Fails if a check of `file` reports anything: the compiler, Nova and the harness have no warnings.
function CheckClean($file) {
  $report = & cmd /c "build\bin\sag.exe check $file 2>&1"
  $code = $LASTEXITCODE

  if ($report) {
    [Console]::Error.WriteLine(($report -join "`n"))
  }

  if ($code -ne 0) {
    exit 1
  }

  if ($report) {
    [Console]::Error.WriteLine("error: ``$file`` has warnings")
    exit 1
  }
}

foreach ($dir in @('build\stage0', 'build\stage1')) {
  if (Test-Path $dir) {
    Remove-Item -Recurse -Force $dir
  }
}

foreach ($dir in @('build\stage0', 'build\stage1', 'build\bin')) {
  New-Item -ItemType Directory -Force $dir | Out-Null
}

# The seed of this host: the C the compiler generates for itself depends on the system
# (docs/adr/0107-a-seed-per-host.md, Q767).
$hosts = @('windows-x86_64', 'linux-x86_64', 'linux-aarch64', 'macos-aarch64', 'macos-x86_64')
$hostArch = switch ($env:PROCESSOR_ARCHITECTURE) {
  'AMD64' { 'x86_64' }
  'ARM64' { 'aarch64' }
  default { $env:PROCESSOR_ARCHITECTURE }
}
$hostName = "windows-$hostArch"
$seed = "bootstrap\seed\$hostName"

if (-not (Test-Path "$seed\sag.c")) {
  [Console]::Error.WriteLine("error: there is no seed for this host, ``$hostName``; the hosts with one are $($hosts -join ', ')")
  exit 1
}

# LLVM (docs/adr/0131-llvm-in-the-toolchain.md): the static libraries, headers and `llvm-config`
# of the submodule's commit, in `build\llvm\`, with the commit in `build\llvm\commit`.
$lock = 'tools\llvm.lock'
$lockLines = Get-Content $lock
$lockedCommit = ($lockLines | Where-Object { $_ -match '^commit ' } | Select-Object -First 1) -replace '^commit ', ''
# Without git (a source archive), the commit of the lock.
try {
  $commit = & git rev-parse HEAD:llvm-project 2>$null
} catch {
  $commit = $null
}

if ($LASTEXITCODE -ne 0 -or -not $commit) {
  $commit = $lockedCommit
}

# Builds LLVM from the submodule (Q905): only what `sag` links, without optional dependencies, with
# the static C runtime, as the programs clang links.
function BuildLlvm {
  if (-not (Test-Path 'llvm-project\llvm\CMakeLists.txt')) {
    [Console]::Error.WriteLine('error: the submodule `llvm-project` is missing: run `git submodule update --init --depth 1 llvm-project`')
    exit 1
  }

  Step 'LLVM: build the submodule (about an hour)'

  if (Test-Path 'build\llvm') {
    Remove-Item -Recurse -Force 'build\llvm'
  }

  Invoke 'cmake' @('-S', 'llvm-project\llvm', '-B', 'build\llvm-build', '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
    "-DCMAKE_INSTALL_PREFIX=$root\build\llvm", '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded',
    '-DLLVM_TARGETS_TO_BUILD=all', '-DLLVM_ENABLE_PROJECTS=', '-DLLVM_ENABLE_ASSERTIONS=OFF',
    '-DLLVM_ENABLE_ZLIB=OFF', '-DLLVM_ENABLE_ZSTD=OFF', '-DLLVM_ENABLE_LIBXML2=OFF', '-DLLVM_ENABLE_LIBEDIT=OFF',
    '-DLLVM_ENABLE_LIBPFM=OFF', '-DLLVM_ENABLE_Z3_SOLVER=OFF', '-DLLVM_INCLUDE_TESTS=OFF',
    '-DLLVM_INCLUDE_EXAMPLES=OFF', '-DLLVM_INCLUDE_BENCHMARKS=OFF', '-DLLVM_INCLUDE_DOCS=OFF',
    '-DLLVM_DISTRIBUTION_COMPONENTS=llvm-headers;llvm-libraries;llvm-config')
  Invoke 'ninja' @('-C', 'build\llvm-build', 'install-distribution')
}

# Downloads the archive of this host that CI built for the commit (Q906, Q907); `$false` if the
# lock has none.
function DownloadLlvm {
  if ($commit -ne $lockedCommit) {
    return $false
  }

  $line = $lockLines | Where-Object { $_ -match "^$hostName " } | Select-Object -First 1

  if (-not $line) {
    return $false
  }

  $expected = ($line -split ' ')[1]
  $archive = "build\llvm-$hostName.tar.gz"
  $short = $commit.Substring(0, 12)

  # To the console: what a function writes to its output is what it returns.
  Step "LLVM: download the archive of $hostName" | Out-Host
  Invoke 'curl.exe' @('--proto', '=https', '-fSL', '-o', $archive, "https://github.com/Juanestban/sagitario/releases/download/llvm-$short/llvm-$hostName.tar.gz")
  $actual = (Get-FileHash -Algorithm SHA256 $archive).Hash.ToLowerInvariant()

  if ($actual -ne $expected) {
    [Console]::Error.WriteLine("error: $archive has the SHA-256 $actual, not the $expected of $lock")
    exit 1
  }

  if (Test-Path 'build\llvm') {
    Remove-Item -Recurse -Force 'build\llvm'
  }

  Invoke 'tar' @('-xzf', $archive, '-C', 'build')
  Remove-Item -Force $archive
  return $true
}

if ($buildLlvm) {
  BuildLlvm
  Step 'done: build\llvm'
  exit 0
}

if ($env:SAG_LLVM) {
  $llvmConfig = $env:SAG_LLVM
} else {
  $llvmConfig = 'build\llvm\bin\llvm-config.exe'
  $made = if (Test-Path 'build\llvm\commit') { (Get-Content 'build\llvm\commit' -Raw).Trim() } else { '' }

  if ($made -ne $commit) {
    if (-not (DownloadLlvm)) {
      Step "no archive of LLVM for $commit on ${hostName}: building it"
      BuildLlvm
    }

    Set-Content -Path 'build\llvm\commit' -Value $commit
  }
}

Step "LLVM $(& $llvmConfig --version), from $llvmConfig"
$llvmLibdir = (& $llvmConfig --libdir).Trim()
# The libraries of LLVM and its system libraries (Q910), as `LLVMCore.lib`; MSVC's C++ standard
# library is named by LLVM's objects themselves.
$llvmLibs = @((& $llvmConfig --link-static --libnames all) -split '\s+') + @((& $llvmConfig --link-static --system-libs) -split '\s+') |
  Where-Object { $_ } | ForEach-Object { $_ -replace '\.lib$', '' }
$sagLlvm = @('--link-search', $llvmLibdir) + ($llvmLibs | ForEach-Object { @('--link-lib', $_) })

Step "stage 0: the seed, with $cc"
$sources = @("$seed\sag.c")
# The units of the FFI are translation units of their own, as `sag` compiles them. They declare the
# C library's functions without its headers, which clang asks for those that take a `FILE`
# (`fwrite`, `fread`): its own declarations of them are left out.
$units = @('sag_ffi', 'sag_std_ffi') | Where-Object { Test-Path "$seed\$_.c" }

foreach ($unit in $units) {
  Invoke $cc @('-std=c11', '-pedantic-errors', '-O2', '-fno-builtin', '-c', "$seed\$unit.c", '-o', "build\stage0\$unit.o")
  $sources += "build\stage0\$unit.o"
}

# The flags `sag` uses for the generated C in release mode, and the stack it reserves on Windows,
# the default of Linux and macOS.
Invoke $cc (@('-std=c11', '-pedantic-errors', '-O2', '-DSAG_RELEASE', '-I', 'bootstrap', '-o', 'build\stage0\sag.exe') + $sources +
  @('-Wl,/STACK:8388608', "-L$llvmLibdir") + ($llvmLibs | ForEach-Object { "-l$_" }))

Step 'stage 1'
Invoke 'build\stage0\sag.exe' (@('build') + $mode + @('compiler/src/main.sag', '--output', 'build\stage1\sag.exe') + $sagLlvm)

Step 'stage 2'
Invoke 'build\stage1\sag.exe' (@('build') + $mode + @('compiler/src/main.sag', '--output', 'build\bin\sag.exe') + $sagLlvm)

Step 'fixed point: stages 1 and 2 generate the same C'
# Through cmd, which writes the bytes of the C as they are.
Invoke 'cmd' @('/c', 'build\stage1\sag.exe check --dump=c compiler/src/main.sag > build\stage1\sag.c')
Invoke 'cmd' @('/c', 'build\bin\sag.exe check --dump=c compiler/src/main.sag > build\sag.c')

$first = Get-FileHash 'build\stage1\sag.c'
$second = Get-FileHash 'build\sag.c'

if ($first.Hash -ne $second.Hash) {
  [Console]::Error.WriteLine('error: stages 1 and 2 generate different C for the compiler (build\stage1\sag.c, build\sag.c)')
  exit 1
}

# A seed generated on another machine is the one this host generates (Q768).
Invoke 'cmd' @('/c', "build\bin\sag.exe check --dump=c --seed-host $hostName compiler/src/main.sag > build\seed-host.c")

if ((Get-FileHash 'build\seed-host.c').Hash -ne $second.Hash) {
  [Console]::Error.WriteLine("error: ``--seed-host $hostName`` generates other C than stage 2 on this host (build\seed-host.c, build\sag.c)")
  exit 1
}

Step 'no warnings in the compiler, Nova and the harness'
CheckClean 'compiler/src/main.sag'
CheckClean 'compiler/src/nova_main.sag'
CheckClean 'tests/harness/main.sag'

Step 'nova'
Invoke 'build\bin\sag.exe' (@('build') + $mode + @('compiler/src/nova_main.sag', '--output', 'build\bin\nova.exe'))

if ($updateSeed) {
  Step "update the seeds: $($hosts -join ', ')"
  $utf8 = New-Object System.Text.UTF8Encoding $false

  foreach ($target in $hosts) {
    $dir = Join-Path $PWD "bootstrap\seed\$target"

    Invoke 'cmd' @('/c', "build\bin\sag.exe check --dump=c --seed-host $target compiler/src/main.sag > build\seed-$target.c")
    New-Item -ItemType Directory -Force $dir | Out-Null

    # `--dump=c` gives the program, then each unit of the FFI after its marker line.
    $text = [IO.File]::ReadAllText((Join-Path $PWD "build\seed-$target.c"))
    $units = @{}

    foreach ($unit in @('sag_std_ffi.c', 'sag_ffi.c')) {
      $marker = "/* ---- $unit ---- */`n"
      $at = $text.IndexOf($marker)
      Remove-Item (Join-Path $dir $unit) -ErrorAction SilentlyContinue

      if ($at -ge 0) {
        $units[$unit] = $text.Substring($at + $marker.Length)
        $text = $text.Substring(0, $at)
      }
    }

    $units['sag.c'] = $text

    foreach ($unit in $units.Keys) {
      [IO.File]::WriteAllText((Join-Path $dir $unit), $units[$unit], $utf8)
    }
  }

  Copy-Item 'runtime\sagitario_runtime.h' 'bootstrap\'
}

if ($install) {
  $bin = Join-Path $env:USERPROFILE '.sagitario\bin'

  Step "install to $bin"
  New-Item -ItemType Directory -Force $bin | Out-Null

  # A running executable cannot be overwritten on Windows, but it can be renamed.
  foreach ($tool in @('sag', 'nova')) {
    $target = Join-Path $bin "$tool.exe"
    $old = Join-Path $bin "$tool.old.exe"

    if (Test-Path $old) {
      Remove-Item -Force $old -ErrorAction SilentlyContinue
    }

    if (Test-Path $target) {
      Move-Item -Force $target $old
    }

    Copy-Item "build\bin\$tool.exe" $target
  }

  $path = [Environment]::GetEnvironmentVariable('Path', 'User')
  $entries = if ($path) { $path -split ';' } else { @() }

  if ($entries -notcontains $bin) {
    [Environment]::SetEnvironmentVariable('Path', (($entries + $bin) | Where-Object { $_ }) -join ';', 'User')
    Write-Output "added $bin to the PATH of the user; open a new terminal to use sag and nova"
  }
}

if ($dist) {
  # The archive of a release (docs/adr/0068-releases-and-distribution.md): `sag` and `nova` in
  # `bin\`, with the licenses and the README, named after the version and the host.
  $version = ((& 'build\bin\sag.exe' --version) -split ' ')[1]
  $name = "sagitario-$version-x86_64-pc-windows-msvc"
  $staging = "build\dist\$name"

  Step "archive build\dist\$name.zip"

  if (Test-Path 'build\dist') {
    Remove-Item -Recurse -Force 'build\dist'
  }

  New-Item -ItemType Directory -Force "$staging\bin" | Out-Null
  Copy-Item 'build\bin\sag.exe', 'build\bin\nova.exe' "$staging\bin\"
  Copy-Item 'LICENSE-MIT', 'LICENSE-APACHE', 'README.md' "$staging\"

  # ZipFile writes `/` between the directories of an entry, as every unzip expects.
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::CreateFromDirectory((Join-Path $root $staging), (Join-Path $root "build\dist\$name.zip"), 'Optimal', $true)
}

Step 'done: build\bin\sag.exe and build\bin\nova.exe'
