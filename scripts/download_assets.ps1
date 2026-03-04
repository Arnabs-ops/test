<#
Simple interactive asset downloader for the project.

Usage: run from PowerShell (Windows):
  pwsh .\scripts\download_assets.ps1

The script will create an `assets/` directory and prompt for URLs to download:
- Terrain albedo (diffuse) image
- Terrain normal map (optional)
- Sky/HDR image (optional)

You can paste direct URLs (http/https). If you prefer to download specific AmbientCG/PolyHaven assets,
open the asset page in your browser, copy the direct file URL (right-click -> copy link) and paste it here.

The script does basic validation and saves files under `assets/terrain/` and `assets/sky/`.
#>
param()

Write-Host "Preparing assets directory..."
$root = Join-Path -Path (Get-Location) -ChildPath "assets"
if (-Not (Test-Path $root)) { New-Item -ItemType Directory -Path $root | Out-Null }

$terrainDir = Join-Path $root "terrain"
if (-Not (Test-Path $terrainDir)) { New-Item -ItemType Directory -Path $terrainDir | Out-Null }

$skyDir = Join-Path $root "sky"
if (-Not (Test-Path $skyDir)) { New-Item -ItemType Directory -Path $skyDir | Out-Null }

function Download-File($url, $outPath) {
    try {
        Write-Host "Downloading $url -> $outPath"
        Invoke-WebRequest -Uri $url -OutFile $outPath -UseBasicParsing -ErrorAction Stop
        Write-Host "Saved: $outPath"
        return $true
    } catch {
        Write-Host "Failed to download $url : $_" -ForegroundColor Red
        return $false
    }
}

Write-Host "Enter terrain albedo (diffuse) image URL (or leave empty to skip):"
$albedo = Read-Host
if ($albedo -and $albedo.Trim().Length -gt 0) {
    $fname = Split-Path $albedo -Leaf
    $out = Join-Path $terrainDir $fname
    Download-File $albedo $out | Out-Null
}

Write-Host "Enter terrain normal map URL (or leave empty to skip):"
$normal = Read-Host
if ($normal -and $normal.Trim().Length -gt 0) {
    $fname = Split-Path $normal -Leaf
    $out = Join-Path $terrainDir $fname
    Download-File $normal $out | Out-Null
}

Write-Host "Enter sky/HDR image URL (optional, e.g. .hdr) (or leave empty to skip):"
$sky = Read-Host
if ($sky -and $sky.Trim().Length -gt 0) {
    $fname = Split-Path $sky -Leaf
    $out = Join-Path $skyDir $fname
    Download-File $sky $out | Out-Null
}

Write-Host "Done. Check the assets folder: $root"
