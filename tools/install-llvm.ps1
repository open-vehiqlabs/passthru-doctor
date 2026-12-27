$ErrorActionPreference = 'Stop'
$archive = Join-Path $env:RUNNER_TEMP 'llvm.tar.xz'
Invoke-WebRequest 'https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.7/clang%2Bllvm-23.1.7-x86_64-pc-windows-msvc.tar.xz' -OutFile $archive
if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne '3E54D03209F260E806A303304766CE1C8451B931F846FBFB94938416C632EAC0') { throw 'The LLVM archive does not have the expected SHA-256 sum.' }
tar -xf $archive -C $env:RUNNER_TEMP
Join-Path $env:RUNNER_TEMP 'clang+llvm-23.1.7-x86_64-pc-windows-msvc\bin' | Out-File -Append -Encoding utf8 $env:GITHUB_PATH
