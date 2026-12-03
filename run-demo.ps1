# Load the official KAG3 demo with the local MinGW build of tvpwin64.exe.
# Requires Windows PowerShell 5.1+. Does not modify third_party/krkrsdl2.
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Demo = Join-Path $Root 'tmp_demo\krkrsdl2-kag'
$KagData = Join-Path $Demo 'external\kag3\data'
$DemoData = Join-Path $Demo 'data-demo'
$Runtime = Join-Path $Demo 'runtime'
$Launch = Join-Path $Demo 'launch'
$MingwBin = 'C:\msys64\mingw64\bin'

function Find-Exe {
    $direct = Join-Path $Root 'build-win\tvpwin64.exe'
    if (Test-Path -LiteralPath $direct) { return $direct }
    $found = Get-ChildItem -LiteralPath (Join-Path $Root 'build-win') -Filter 'tvpwin64.exe' -Recurse -File -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($found) { return $found.FullName }
    throw "tvpwin64.exe not found under build-win. Build with MSYS2 mingw64 first."
}

function Invoke-Robocopy([string]$From, [string]$To) {
    & robocopy $From $To /E /NFL /NDL /NJH /NJS /nc /ns /np | Out-Null
    if ($LASTEXITCODE -ge 8) {
        throw "robocopy failed ($LASTEXITCODE): $From -> $To"
    }
}

if (-not (Test-Path -LiteralPath (Join-Path $KagData 'startup.tjs'))) {
    throw "Demo is missing. Clone https://github.com/krkrsdl2/krkrsdl2-kag3-demo into tmp_demo\krkrsdl2-kag (the krkrsdl2-kag URL does not exist)."
}

New-Item -ItemType Directory -Force -Path $Runtime | Out-Null
if (-not (Test-Path -LiteralPath (Join-Path $Runtime 'startup.tjs'))) {
    Invoke-Robocopy $KagData $Runtime
    if (Test-Path -LiteralPath $DemoData) {
        Invoke-Robocopy $DemoData $Runtime
    }
}

$ExeSrc = Find-Exe
New-Item -ItemType Directory -Force -Path $Launch | Out-Null
$ExeDst = Join-Path $Launch 'tvpwin64.exe'
$srcTime = (Get-Item -LiteralPath $ExeSrc).LastWriteTimeUtc
$dstNeeds = -not (Test-Path -LiteralPath $ExeDst)
if (-not $dstNeeds) {
    $dstNeeds = (Get-Item -LiteralPath $ExeDst).LastWriteTimeUtc -lt $srcTime
}
if ($dstNeeds) {
    if (Test-Path -LiteralPath $ExeDst) { Remove-Item -LiteralPath $ExeDst -Force }
    & cmd.exe /c "mklink /H `"$ExeDst`" `"$ExeSrc`"" | Out-Null
    if (-not (Test-Path -LiteralPath $ExeDst)) {
        Copy-Item -LiteralPath $ExeSrc -Destination $ExeDst -Force
    }
}

# Upstream SysInitImpl.cpp only honors a project path when content-data,
# data.xp3, data.exe, or data already sits beside the executable. A junction
# named "data" keeps that check from swallowing the argument. The folder that
# actually contains startup.tjs is still passed explicitly.
$DataLink = Join-Path $Launch 'data'
if (-not (Test-Path -LiteralPath $DataLink)) {
    & cmd.exe /c "mklink /J `"$DataLink`" `"$Runtime`"" | Out-Null
    if (-not (Test-Path -LiteralPath $DataLink)) {
        throw "Could not create data junction at $DataLink"
    }
}

$objdump = Join-Path $MingwBin 'objdump.exe'
if (Test-Path -LiteralPath $objdump) {
    $dump = & $objdump -p $ExeDst 2>&1 | Out-String
    $runtimeDlls = @('libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')
    foreach ($dll in $runtimeDlls) {
        if ($dump -match [regex]::Escape($dll)) {
            $src = Join-Path $MingwBin $dll
            $dst = Join-Path $Launch $dll
            if (Test-Path -LiteralPath $src) {
                Copy-Item -LiteralPath $src -Destination $dst -Force
                Write-Output "copied runtime DLL: $dll"
            } else {
                Write-Warning "tvpwin64.exe imports $dll but it was not found in $MingwBin"
            }
        }
    }
}

Write-Output "exe: $ExeDst"
Write-Output "project: $Runtime"
Start-Process -FilePath $ExeDst -WorkingDirectory $Runtime -ArgumentList @($Runtime)
