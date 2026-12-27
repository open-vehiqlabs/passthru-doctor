param(
	[Parameter(Mandatory = $true)]
	[ValidateSet('format', 'tidy', 'test', 'coverage', 'sanitize', 'release', 'all')]
	[string]$Task
)

$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$llvmVersion = '23.1.7'

function Assert-Success([string]$What) {
	if ($LASTEXITCODE -ne 0) { throw "$What failed with exit code $LASTEXITCODE" }
}

function Assert-Toolchain {
	foreach ($tool in 'clang-cl', 'lld-link', 'clang-format', 'clang-tidy', 'clang-query', 'llvm-cov', 'llvm-profdata') {
		$version = (& $tool --version) -join ' '
		Assert-Success "$tool --version"
		if ($version -notmatch "\b$([regex]::Escape($llvmVersion))\b") { throw "PassThru Doctor builds with LLVM $llvmVersion; $tool on PATH is another version." }
	}
	$folder = Split-Path -Parent (Get-Command clang-cl).Source
	foreach ($tool in 'llvm-rc', 'llvm-lib') {
		if ((Split-Path -Parent (Get-Command $tool).Source) -ne $folder) { throw "$tool has no version option, so it must come from the folder of clang-cl: $folder" }
	}
}

function Invoke-InDeveloperShell([string]$Architecture, [scriptblock]$Body) {
	$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
	$studio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
	if (-not $studio) { throw 'The Visual Studio C++ build tools and Windows SDK are needed.' }
	$saved = Get-ChildItem env: | ForEach-Object { [pscustomobject]@{ Name = $_.Name; Value = $_.Value } }
	try {
		$env:PATH = "$(Split-Path -Parent $vswhere);$env:PATH"
		cmd /c "`"$studio\VC\Auxiliary\Build\vcvarsall.bat`" $Architecture >nul && set" | ForEach-Object {
			if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
		}
		& $Body
	}
	finally {
		Get-ChildItem env: | Where-Object { $saved.Name -notcontains $_.Name } | ForEach-Object { Remove-Item "env:$($_.Name)" }
		$saved | ForEach-Object { Set-Item -Path "env:$($_.Name)" -Value $_.Value }
	}
}

function Build-Preset([string]$Preset, [string]$Architecture, [switch]$Test) {
	Invoke-InDeveloperShell $Architecture {
		cmake --preset $Preset | Out-Null
		Assert-Success "configure $Preset"
		cmake --build --preset $Preset
		Assert-Success "build $Preset"
		if ($Test) {
			ctest --preset $Preset
			Assert-Success "test $Preset"
		}
	}
}

function Invoke-Format {
	$sources = git ls-files '*.cpp' '*.hpp'
	clang-format --style=file --dry-run --Werror @sources
	Assert-Success 'clang-format'
	python -B tools/rules.py
	Assert-Success 'the convention rules'
}

function Invoke-Tidy {
	Build-Preset 'x64' 'x64'
	Invoke-InDeveloperShell 'x64' {
		python -B tools/tidy.py build/x64
		Assert-Success 'clang-tidy'
	}
}

function Invoke-Test {
	Build-Preset 'x86' 'x86'
	Build-Preset 'x64' 'x64' -Test
	Invoke-InDeveloperShell 'x86' { ctest --preset x86; Assert-Success 'test x86' }
}

function Invoke-Coverage {
	Build-Preset 'x86' 'x86'
	$profiles = Join-Path (Get-Location) 'build/coverage/profiles'
	Remove-Item -Recurse -Force $profiles -ErrorAction SilentlyContinue
	$env:LLVM_PROFILE_FILE = "$profiles\%p.profraw"
	try { Build-Preset 'coverage' 'x64' -Test }
	finally { Remove-Item env:LLVM_PROFILE_FILE }
	llvm-profdata merge -sparse (Get-ChildItem "$profiles\*.profraw").FullName -o build/coverage/merged.profdata
	Assert-Success 'llvm-profdata'
	$objects = @('build/coverage/passthru-doctor.exe', '-object', 'build/coverage/tests/passthrudoctor_tests.exe')
	$filters = @('-instr-profile=build/coverage/merged.profdata', '-path-equivalence=build,.', '-ignore-filename-regex=[\\/]tests[\\/]|generated')
	llvm-cov report @objects @filters -show-branch-summary
	Assert-Success 'llvm-cov report'
	$totals = (llvm-cov export @objects @filters -summary-only | ConvertFrom-Json).data[0].totals
	foreach ($kind in 'lines', 'branches', 'functions', 'regions') {
		if ($totals.$kind.percent -ne 100) { throw "$kind coverage is $($totals.$kind.percent)%, not 100%" }
	}
}

function Invoke-Sanitize {
	Build-Preset 'x86' 'x86'
	Build-Preset 'sanitize' 'x64' -Test
}

function Get-Version([string]$Program) {
	$answer = (& $Program --version) -join "`n"
	Assert-Success "$Program --version"
	if ($answer -notmatch '^PassThru Doctor (\d+\.\d+\.\d+)$') { throw "$Program --version answers '$answer', not 'PassThru Doctor <version>'" }
	$Matches[1]
}

function Invoke-Release {
	$dist = 'build/dist'
	Remove-Item -Recurse -Force $dist -ErrorAction SilentlyContinue
	New-Item -ItemType Directory $dist | Out-Null
	$programs = @{ x86 = 'passthru-doctor-x86.exe'; x64 = 'passthru-doctor.exe' }
	foreach ($architecture in 'x86', 'x64') {
		$preset = "release-$architecture"
		Build-Preset $preset $architecture
		Invoke-InDeveloperShell $architecture {
			cmake --preset $preset -B "build/$preset-again" | Out-Null
			Assert-Success "configure the second $preset"
			cmake --build "build/$preset-again"
			Assert-Success "build the second $preset"
		}
		$name = $programs[$architecture]
		$first = (Get-FileHash "build/$preset/$name" -Algorithm SHA256).Hash
		$second = (Get-FileHash "build/$preset-again/$name" -Algorithm SHA256).Hash
		if ($first -ne $second) { throw "$name differs between two builds: $first and $second" }
		Copy-Item "build/$preset/$name" $dist
	}
	Copy-Item LICENSE $dist
	$version = Get-Version "$dist/$($programs.x64)"
	$other = Get-Version "$dist/$($programs.x86)"
	if ($other -ne $version) { throw "$($programs.x86) is version $other, $($programs.x64) is version $version" }
	$archive = "passthru-doctor-$version-windows.zip"
	python -B tools/archive.py "$dist/$archive" "$dist/$($programs.x64)" "$dist/$($programs.x86)" "$dist/LICENSE"
	Assert-Success 'the release archive'
	$programs.x64, $programs.x86, $archive | ForEach-Object {
		"$((Get-FileHash "$dist/$_" -Algorithm SHA256).Hash.ToLowerInvariant())  $_"
	} | Set-Content -Encoding ascii "$dist/SHA256SUMS"
	Get-Content "$dist/SHA256SUMS"
}

Assert-Toolchain
switch ($Task) {
	'format' { Invoke-Format }
	'tidy' { Invoke-Tidy }
	'test' { Invoke-Test }
	'coverage' { Invoke-Coverage }
	'sanitize' { Invoke-Sanitize }
	'release' { Invoke-Release }
	'all' { Invoke-Format; Invoke-Test; Invoke-Tidy; Invoke-Coverage; Invoke-Sanitize; Invoke-Release }
}
