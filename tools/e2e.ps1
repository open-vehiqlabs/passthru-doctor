param(
	[Parameter(Mandatory = $true)][string]$Dist,
	[Parameter(Mandatory = $true)][string]$Fakes64,
	[Parameter(Mandatory = $true)][string]$Fakes32,
	[switch]$IKnowThisWritesHklm
)

$ErrorActionPreference = 'Stop'
if ($env:PASSTHRUDOCTOR_E2E -ne '1' -and -not $IKnowThisWritesHklm) {
	throw 'e2e.ps1 writes driver registrations into HKLM. It runs in CI, where PASSTHRUDOCTOR_E2E=1, or with -IKnowThisWritesHklm on a throwaway machine.'
}

$root = 'C:\PassThruDoctorE2E'
$native = 'HKLM:\SOFTWARE\PassThruSupport.04.04'
$wow = 'HKLM:\SOFTWARE\WOW6432Node\PassThruSupport.04.04'
$old = 'HKLM:\SOFTWARE\PassThruSupport'
$programFiles32 = Join-Path ${env:ProgramFiles(x86)} 'PassThruDoctorE2E'
$programFiles64 = Join-Path $env:ProgramW6432 'PassThruDoctorE2E'
$tool64 = Join-Path $Dist 'passthru-doctor.exe'
$tool32 = Join-Path $Dist 'passthru-doctor-x86.exe'
$failures = [System.Collections.Generic.List[string]]::new()
$created = [System.Collections.Generic.List[string]]::new()

function Assert-That([bool]$Condition, [string]$What) {
	if (-not $Condition) { $failures.Add($What); Write-Host "FAIL $What" } else { Write-Host "ok   $What" }
}

function New-Key([string]$Path) {
	if (-not (Test-Path $Path)) {
		New-Item -Path $Path -Force | Out-Null
		$created.Add($Path)
	}
}

function Register-Device([string]$Base, [string]$Key, [string]$Library, [string]$LibraryType = 'String') {
	New-Key $Base
	$path = Join-Path $Base $Key
	New-Key $path
	New-ItemProperty -Path $path -Name Vendor -Value 'E2E Vendor' -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $path -Name Name -Value $Key -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $path -Name ConfigApplication -Value 'C:\Windows\System32\cmd.exe' -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $path -Name FunctionLibrary -Value $Library -PropertyType $LibraryType -Force | Out-Null
	New-ItemProperty -Path $path -Name CAN -Value 1 -PropertyType DWord -Force | Out-Null
	return $path
}

function Invoke-Tool([string]$Tool, [string[]]$Arguments) {
	$text = (& $Tool @Arguments | Out-String)
	return [pscustomobject]@{ Code = $LASTEXITCODE; Text = $text }
}

function Get-Codes($Report, [string]$View, [string]$Device) {
	$entry = $Report.registrations | Where-Object { $_.view -eq $View -and $_.device -eq $Device }
	return @($entry.findings | ForEach-Object { $_.code } | Sort-Object)
}

function Get-Outcome($Report, [string]$View, [string]$Device) {
	return ($Report.registrations | Where-Object { $_.view -eq $View -and $_.device -eq $Device }).deviceCheck.outcome
}

function Test-Codes($Report, [string]$View, [string]$Device, [string[]]$Expected, [string]$Label) {
	$actual = (Get-Codes $Report $View $Device) -join ','
	$wanted = (@($Expected | Sort-Object)) -join ','
	Assert-That ($actual -eq $wanted) "$Label ${View} '$Device' has findings [$wanted] (got [$actual])"
}

function Get-Audit {
	$lines = @(auditpol /get "/subcategory:$auditSubcategory" /r)
	if ($LASTEXITCODE -ne 0) { throw "auditpol /get failed with exit code $LASTEXITCODE" }
	$rows = @($lines | Where-Object { $_ } | ConvertFrom-Csv)
	$setting = if ($rows.Count -eq 1) { $rows[0].'Inclusion Setting' } else { $null }
	if ($setting -notin 'No Auditing', 'Success', 'Failure', 'Success and Failure') { throw "auditpol /get gave no known setting for $auditSubcategory" }
	return [pscustomobject]@{ Success = $setting -like 'Success*'; Failure = $setting -like '*Failure' }
}

function Set-Audit([bool]$Success, [bool]$Failure) {
	$successWord = if ($Success) { 'enable' } else { 'disable' }
	$failureWord = if ($Failure) { 'enable' } else { 'disable' }
	auditpol /set "/subcategory:$auditSubcategory" "/success:$successWord" "/failure:$failureWord" | Out-Null
	if ($LASTEXITCODE -ne 0) { throw "auditpol /set failed with exit code $LASTEXITCODE" }
}

function Get-ConnectionEvents {
	try {
		return @(Get-WinEvent -FilterHashtable @{ LogName = 'Security'; Id = 5156, 5157, 5158, 5159; StartTime = $started })
	}
	catch {
		if ($_.FullyQualifiedErrorId -like 'NoMatchingEventsFound*') { return @() }
		throw
	}
}

function Test-Loopback {
	$listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
	$listener.Start()
	try {
		$client = [System.Net.Sockets.TcpClient]::new()
		$client.Connect([System.Net.IPAddress]::Loopback, $listener.LocalEndpoint.Port)
		$listener.AcceptTcpClient().Dispose()
		$client.Dispose()
	}
	finally {
		$listener.Stop()
	}
}

$folders = @($root, $programFiles32, $programFiles64)
$present = @($folders | Where-Object { Test-Path $_ })
if ($present.Count -ne 0) { throw "e2e.ps1 creates and then deletes these folders, so it does not start while they exist: $($present -join ', ')" }

$drive = [char[]](90..68) | Where-Object { -not (Test-Path "$($_):\") } | Select-Object -First 1
$auditSubcategory = '{0CCE9226-69AE-11D9-BED3-505054503030}'
$previousAudit = $null
$started = Get-Date
try {
	New-Item -ItemType Directory -Force "$root\x64", "$root\x86", "$root\program", $programFiles32, $programFiles64 | Out-Null
	Copy-Item "$Fakes64\*.dll" "$root\x64"
	Copy-Item "$Fakes32\*.dll" "$root\x86"
	Copy-Item "$Fakes64\fake-ok.dll" $programFiles64
	Copy-Item "$Fakes32\fake-ok.dll" $programFiles32
	foreach ($copy in 'fake-wrong-machine.dll', 'fake-oversized.dll', 'fake-both-views.dll') {
		Copy-Item "$Fakes64\fake-ok.dll" "$root\x64\$copy"
	}
	subst "$($drive):" "$root\x64"
	$previousAudit = Get-Audit
	Set-Audit $true $true
	if (-not (Get-Audit).Success) { throw 'auditpol did not turn on success auditing of Filtering Platform connections' }

	Register-Device $native 'E2E - Good' "$root\x64\fake-ok.dll" | Out-Null
	Register-Device $wow 'E2E - Good' "$root\x86\fake-ok.dll" | Out-Null
	Register-Device $native 'E2E - Not Connected' "$root\x64\fake-not-connected.dll" | Out-Null
	Register-Device $native 'E2E - In Use' "$root\x64\fake-in-use.dll" | Out-Null
	Register-Device $native 'E2E - Crash' "$root\x64\fake-crash.dll" | Out-Null
	Register-Device $native 'E2E - Hang' "$root\x64\fake-hang.dll" | Out-Null
	Register-Device $wow 'E2E - Wrong Machine' "$root\x64\fake-wrong-machine.dll" | Out-Null
	Register-Device $native 'E2E - Missing Export' "$root\x64\fake-partial.dll" | Out-Null
	$oversized = Register-Device $native 'E2E - Oversized' "$root\x64\fake-oversized.dll"
	New-ItemProperty -Path $oversized -Name AcmeBlob -Value ([byte[]]::new(70000)) -PropertyType Binary -Force | Out-Null
	Register-Device $native 'E2E - Drive Root' "$($drive):\fake-ok.dll" | Out-Null
	Register-Device $native 'E2E - Runtime Load' "$root\x64\fake-runtime-load.dll" | Out-Null
	Register-Device $native 'E2E - Both Views' "$root\x64\fake-both-views.dll" | Out-Null
	Register-Device $wow 'E2E - Both Views' "$root\x64\fake-both-views.dll" | Out-Null
	Register-Device $native 'E2E - Program Files' '%ProgramFiles%\PassThruDoctorE2E\fake-ok.dll' 'ExpandString' | Out-Null
	Register-Device $wow 'E2E - Program Files' '%ProgramFiles%\PassThruDoctorE2E\fake-ok.dll' 'ExpandString' | Out-Null
	Register-Device $native 'E2E - Long Export' "$root\x64\fake-long-name.dll" | Out-Null
	Register-Device $native 'E2E - Sysnative' "$env:WINDIR\Sysnative\fake-ok.dll" | Out-Null
	New-Key $old
	New-Key "$old\E2E Vendor"
	New-ItemProperty -Path "$old\E2E Vendor" -Name Name -Value 'E2E Vendor' -PropertyType String -Force | Out-Null
	New-Key "$old\E2E Vendor\Devices"
	New-Key "$old\E2E Vendor\Devices\E2E Old"
	$device0202 = "$old\E2E Vendor\Devices\E2E Old"
	New-ItemProperty -Path $device0202 -Name Name -Value 'E2E Old' -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $device0202 -Name ProtocolsSupported -Value 'CAN, ISO15765' -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $device0202 -Name ConfigApplication -Value 'C:\Windows\System32\cmd.exe' -PropertyType String -Force | Out-Null
	New-ItemProperty -Path $device0202 -Name FunctionLibrary -Value "$root\x64\fake-0202.dll" -PropertyType String -Force | Out-Null

	$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
	Set-Content -Path "$root\program\AnyCpu.cs" -Value 'class Program { static void Main() { } }'
	& $csc /nologo /platform:anycpu "/out:$root\program\anycpu.exe" "$root\program\AnyCpu.cs" | Out-Null
	Assert-That ($LASTEXITCODE -eq 0) 'the .NET AnyCPU program builds'

	foreach ($tool in $tool64, $tool32) {
		$name = Split-Path -Leaf $tool
		$plain = Invoke-Tool $tool @()
		Assert-That ($plain.Code -eq 1) "$name exits 1 when errors are found (got $($plain.Code))"
		Assert-That ($plain.Text.Contains('The driver DLL is built for x64, but it is registered for 32-bit programs on x64 Windows, which cannot load it.')) "$name explains the wrong machine in plain text"
		Assert-That ($plain.Text.Contains("Device check:  not run (to run it: --open `"E2E - Good`")")) "$name says how to run a device check"
		Assert-That ([regex]::Matches($plain.Text, [regex]::Escape('The same DLL is also registered for 64-bit programs (HKLM\SOFTWARE\PassThruSupport.04.04\E2E - Both Views).')).Count -eq 1) "$name names the registration that shares the DLL once"

		$json = Invoke-Tool $tool @('--json')
		$report = $json.Text | ConvertFrom-Json
		Assert-That ($json.Code -eq 1 -and $null -ne $report.registrations) "$name --json parses"
		Test-Codes $report '64-bit' 'E2E - Good' @('library-unsigned') $name
		Test-Codes $report '32-bit' 'E2E - Good' @('library-unsigned') $name
		Test-Codes $report '32-bit' 'E2E - Wrong Machine' @('library-wrong-machine', 'library-unsigned', 'only-32-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E - Missing Export' @('exports-missing', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E - Oversized' @('vendor-value-too-large', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E - Drive Root' @('library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E Old' @('api-0202', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E - Both Views' @('library-in-both-views', 'library-unsigned') $name
		Test-Codes $report '32-bit' 'E2E - Both Views' @('library-in-both-views', 'library-unsigned', 'library-wrong-machine') $name
		Test-Codes $report '64-bit' 'E2E - Program Files' @('library-expandable', 'library-unsigned') $name
		Test-Codes $report '32-bit' 'E2E - Program Files' @('library-expandable', 'library-unsigned') $name
		Test-Codes $report '64-bit' 'E2E - Long Export' @('library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $report '64-bit' 'E2E - Sysnative' @('library-sysnative', 'only-64-bit-programs') $name

		foreach ($program in @(@($tool64, 'x64', '64-bit'), @($tool32, 'x86', '32-bit'), @("$root\program\anycpu.exe", 'x64', '64-bit'))) {
			$for = Invoke-Tool $tool @('--json', '--for', $program[0])
			$view = ($for.Text | ConvertFrom-Json).program
			Assert-That ($view.machine -eq $program[1] -and $view.view -eq $program[2] -and @($view.usableDevices) -contains 'E2E - Good') "$name --for $(Split-Path -Leaf $program[0]) runs as $($program[1]) and can use E2E - Good"
		}

		$open = (Invoke-Tool $tool @('--json', '--open', 'E2E - Good')).Text | ConvertFrom-Json
		Assert-That ((Get-Outcome $open '64-bit' 'E2E - Good') -eq 'completed' -and (Get-Outcome $open '32-bit' 'E2E - Good') -eq 'completed') "$name --open checks both bitnesses of E2E - Good"

		$all = Invoke-Tool $tool @('--json', '--open-all', '--timeout', '2')
		$every = $all.Text | ConvertFrom-Json
		Assert-That ($all.Code -eq 1) "$name --open-all exits 1"
		Test-Codes $every '64-bit' 'E2E - Not Connected' @('device-not-connected', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $every '64-bit' 'E2E - In Use' @('device-in-use', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $every '64-bit' 'E2E - Crash' @('driver-crashed', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $every '64-bit' 'E2E - Hang' @('driver-hung', 'library-unsigned', 'only-64-bit-programs') $name
		Test-Codes $every '64-bit' 'E2E - Runtime Load' @('library-unsigned', 'only-64-bit-programs') $name
		foreach ($device in 'E2E - Drive Root', 'E2E - Runtime Load', 'E2E - Oversized', 'E2E - Program Files', 'E2E - Long Export') {
			Assert-That ((Get-Outcome $every '64-bit' $device) -eq 'completed') "$name --open-all completes '$device'"
		}
		Assert-That ((Get-Outcome $every '32-bit' 'E2E - Program Files') -eq 'completed') "$name --open-all loads the 32-bit 'E2E - Program Files' from $programFiles32"
		Assert-That ((Get-Outcome $every '32-bit' 'E2E - Wrong Machine') -eq 'completed') "$name --open-all checks the wrong-machine DLL with the helper of its own bitness"
		Assert-That ((Get-Outcome $every '64-bit' 'E2E - Missing Export') -eq 'not-started') "$name --open-all does not start a driver that lacks functions"

		$bad = Invoke-Tool $tool @('--bogus')
		Assert-That ($bad.Code -eq 2 -and $bad.Text.Contains('Unknown option --bogus.')) "$name refuses a wrong command line with exit 2"
	}

	Test-Loopback
	$own = @()
	for ($attempt = 0; $attempt -lt 30 -and $own.Count -eq 0; ++$attempt) {
		Start-Sleep -Milliseconds 500
		$events = Get-ConnectionEvents
		$own = @($events | Where-Object { $_.Id -eq 5156 -and [uint64]$_.Properties[0].Value -eq $PID })
	}
	if ($own.Count -eq 0) { throw 'the audit log shows no connection of this PowerShell process, so it cannot show that the programs opened none' }
	$connections = @($events | Where-Object { [string]$_.Properties[1].Value -match 'passthru-doctor' })
	Assert-That ($connections.Count -eq 0) "no passthru-doctor process opened or bound a network connection ($($connections.Count) events, $($own.Count) of the loopback check)"
}
finally {
	for ($index = $created.Count - 1; $index -ge 0; --$index) {
		Remove-Item -Path $created[$index] -Recurse -Force -ErrorAction SilentlyContinue
	}
	subst "$($drive):" /d 2>$null
	if ($null -ne $previousAudit) {
		try { Set-Audit $previousAudit.Success $previousAudit.Failure }
		catch { Assert-That $false "the audit setting is restored ($_)" }
	}
	Remove-Item -Recurse -Force $folders -ErrorAction SilentlyContinue
	Assert-That (@($folders | Where-Object { Test-Path $_ }).Count -eq 0) 'every folder the run made is removed'
	$left = @($native, $wow, $old) | ForEach-Object { Get-ChildItem $_ -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'E2E*' } }
	Assert-That ($left.Count -eq 0) 'every registration the run made is removed'
}

if ($failures.Count -ne 0) { throw "$($failures.Count) end-to-end check(s) failed" }
Write-Host 'every end-to-end check passed'
