# Runtime discovery only. No installation or persistent PATH/policy changes.
$ErrorActionPreference = "Stop"
$monitorServerArguments = @($args)
$monitorCandidates = @()

function Add-MonitorPython
{
    param([string]$Executable, [string[]]$Prefix = @())

    if ($Executable -and (Test-Path -LiteralPath $Executable -PathType Leaf))
    {
        $script:monitorCandidates += [pscustomobject]@{
            Executable = $Executable
            Prefix = $Prefix
        }
    }
}

if ($env:BASEGAMES_PYTHON)
{
    Add-MonitorPython -Executable $env:BASEGAMES_PYTHON
}

foreach ($monitorCommandName in @("py.exe", "python.exe", "python3.exe"))
{
    $monitorCommands = @(Get-Command $monitorCommandName -CommandType Application -All -ErrorAction SilentlyContinue)
    foreach ($monitorCommand in $monitorCommands)
    {
        # Do not launch Windows Store aliases when no Python is installed.
        if ($monitorCommand.Source -match '\\Microsoft\\WindowsApps\\')
        {
            continue
        }

        if ($monitorCommandName -eq "py.exe")
        {
            Add-MonitorPython -Executable $monitorCommand.Source -Prefix @("-3")
        }
        else
        {
            Add-MonitorPython -Executable $monitorCommand.Source
        }
    }
}

if ($env:LOCALAPPDATA)
{
    $monitorPythonRoot = Join-Path $env:LOCALAPPDATA "Programs\Python"
    if (Test-Path -LiteralPath $monitorPythonRoot -PathType Container)
    {
        foreach ($monitorInstall in (Get-ChildItem -LiteralPath $monitorPythonRoot -Directory))
        {
            Add-MonitorPython -Executable (Join-Path $monitorInstall.FullName "python.exe")
        }
    }
}

if ($env:USERPROFILE)
{
    # Optional existing Codex runtime. Other PCs can use ordinary Python instead.
    Add-MonitorPython -Executable (Join-Path $env:USERPROFILE ".cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe")
}

$monitorSelected = $null
foreach ($monitorCandidate in $monitorCandidates)
{
    $monitorPrefix = @($monitorCandidate.Prefix)
    try
    {
        & $monitorCandidate.Executable @monitorPrefix -c "import sys; raise SystemExit(0 if sys.version_info >= (3, 9) else 1)" 2>$null | Out-Null
        if ($LASTEXITCODE -eq 0)
        {
            $monitorSelected = $monitorCandidate
            break
        }
    }
    catch
    {
        continue
    }
}

if ($null -eq $monitorSelected)
{
    Write-Host "No usable Python 3.9+ runtime was found."
    Write-Host "Install Python 3.9+ or set BASEGAMES_PYTHON to the full path of python.exe."
    Write-Host "Then run start-monitor.cmd again."
    exit 1
}

Write-Host ("[Monitor] Python: " + $monitorSelected.Executable)
$monitorPrefix = @($monitorSelected.Prefix)
try
{
    & $monitorSelected.Executable @monitorPrefix (Join-Path $PSScriptRoot "server.py") @monitorServerArguments
    exit $LASTEXITCODE
}
catch
{
    Write-Host ("[Monitor] Could not start: " + $_.Exception.Message)
    exit 1
}
