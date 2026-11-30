param(
	[ValidateSet('Debug', 'Release', 'All')]
	[string] $Configuration = 'All',
	[ValidateSet('Win32', 'x64')]
	[string] $Platform = 'Win32'
)

$ErrorActionPreference = 'Stop'
$trackRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$trackLogs = Join-Path $trackRoot 'tests\results\TrackBarLogs'
$trackDesktop = Join-Path $trackRoot 'tests\results\bin\QuadooListViewTestDesktop.exe'
New-Item -ItemType Directory -Path $trackLogs -Force | Out-Null
$trackConfigurations = @('Debug', 'Release')
if ($Configuration -ne 'All')
{
	$trackConfigurations = @($Configuration)
}

function Invoke-TrackCheck
{
	param([string] $Name, [string] $Program, [string] $TestSwitch)
	$trackPrefix = $trackConfiguration
	if ($Platform -eq 'x64')
	{
		$trackPrefix += '-x64'
	}
	$trackLog = Join-Path $trackLogs "$trackPrefix-$Name.log"
	$trackError = Join-Path $trackLogs "$trackPrefix-$Name-stderr.log"
	$trackProgram = Join-Path $trackOutput $Program
	$trackArguments = @($TestSwitch, '--trace')
	if ($Program -eq 'QuadooApplicationTests.exe')
	{
		$trackArguments = @($TestSwitch)
	}
	$trackOptions = @{
		FilePath = $trackProgram
		ArgumentList = $trackArguments
		WorkingDirectory = $trackRoot
		WindowStyle = 'Hidden'
		RedirectStandardOutput = $trackLog
		RedirectStandardError = $trackError
		PassThru = $true
	}
	if (Test-Path -LiteralPath $trackDesktop)
	{
		$trackOptions.FilePath = $trackDesktop
		$trackOptions.ArgumentList = @("`"$trackProgram`"") + $trackArguments
	}
	$trackProcess = Start-Process @trackOptions
	$trackTimer = [Diagnostics.Stopwatch]::StartNew()
	while (!$trackProcess.WaitForExit(1000))
	{
		if ($trackTimer.Elapsed.TotalSeconds -gt 180)
		{
			& taskkill.exe /PID $trackProcess.Id /T /F | Out-Null
			throw "$Name timed out; see $trackLog"
		}
	}
	$trackProcess.WaitForExit()
	Get-Content -LiteralPath $trackLog -Tail 4
	if ($trackProcess.ExitCode -ne 0)
	{
		Get-Content -LiteralPath $trackError -Tail 8
		throw "$Name failed with exit code $($trackProcess.ExitCode); see $trackLog"
	}
}

foreach ($trackConfiguration in $trackConfigurations)
{
	$trackOutput = Join-Path $trackRoot "tests\results\bin\$trackConfiguration"
	if ($Platform -eq 'x64')
	{
		$trackOutput = Join-Path $trackOutput 'x64'
	}
	Invoke-TrackCheck 'native' 'QuadooFormHarness.exe' '--trackbar-only'
	Invoke-TrackCheck 'designer' 'QuadooFormDesignerTests.exe' '--trackbar-only'
	Invoke-TrackCheck 'studio' 'QuadooStudioIntegrationTests.exe' '--trackbar-only'
	Invoke-TrackCheck 'script' 'QuadooApplicationTests.exe' '--trackbar-only'
	Invoke-TrackCheck 'status-panels' 'QuadooApplicationTests.exe' '--status-panels-only'
}
