<#
Simple build+run helper that uses MSYS2 MinGW64 for building.
Run this from PowerShell. It will invoke the MSYS2 bash to configure, build and run.
#>

Param()

$msysBash = 'C:\msys64\usr\bin\bash.exe'
if (-Not (Test-Path $msysBash)) {
    Write-Error "MSYS2 bash not found at $msysBash. Install MSYS2 first."
    exit 1
}

# $MyInvocation.MyCommand.Definition points to the script file (scripts\build_run.ps1).
# We want the project root (parent of the scripts directory).
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$projDir = Split-Path -Parent $scriptDir
# Convert Windows path (e.g. C:\path\to\proj) to MSYS path (/c/path/to/proj)
$drive = $projDir.Substring(0,1).ToLower()
$rest = $projDir.Substring(2) -replace '\\','/'
$msysPath = "/$drive$rest"

$bashCmd = @"
export PATH=/mingw64/bin:$PATH
cd '$msysPath'
cmake -S . -B build -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release
mingw32-make -C build
./build/black_window.exe
"@

& $msysBash -lc $bashCmd

exit $LASTEXITCODE
