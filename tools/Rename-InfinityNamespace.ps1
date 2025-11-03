# tools\Rename-InfinityNamespace.Fast.ps1
# All comments are in English (as per your rule).
param(
    [Parameter(Mandatory=$false)][string]$Root = "."
)

Write-Host "Scanning under: $Root"

$include = @("*.hpp","*.h","*.cpp","*.c","*.ipp","*.tpp")
$excludeDirs = @(
    ".git","build","out","dist","artifacts",
    "cmake-build-debug","cmake-build-release",".idea",".vscode"
)

# Replacement map (longest first to avoid partial overlaps)
$replacements = @(
@{ From = "::inf_esc::hal"; To = "::inf_esc::hal" },
@{ From = "::inf_esc::drv"; To = "::inf_esc::drv" },
@{ From = "::inf_esc";      To = "::inf_esc"      },
@{ From = "namespace inf_esc::hal"; To = "namespace inf_esc::hal" },
@{ From = "namespace inf_esc::drv"; To = "namespace inf_esc::drv" },
@{ From = "namespace inf_esc";      To = "namespace inf_esc"      }
)

# Walk files
$files = Get-ChildItem -Path $Root -Recurse -File -Include $include `
  | Where-Object {
$p = $_.FullName
-not ($excludeDirs | ForEach-Object { $p -like "*\$_\*" })
}

$totalChanges = 0
foreach ($f in $files) {
$orig = Get-Content -LiteralPath $f.FullName -Raw
$mod  = $orig
$fileChanges = 0

foreach ($r in $replacements) {
$before = $mod
$mod = $mod -replace [regex]::Escape($r.From), $r.To
if ($mod -ne $before) {
$fileChanges += ([regex]::Matches($before, [regex]::Escape($r.From))).Count
}
}

if ($fileChanges -gt 0) {
# Preserve encoding: use BOM if original had BOM; otherwise no BOM
$encoding = (Get-Content -LiteralPath $f.FullName -Raw -Encoding Byte)
$hasBom = ($encoding.Length -ge 3 -and $encoding[0] -eq 0xEF -and $encoding[1] -eq 0xBB -and $encoding[2] -eq 0xBF)
if ($hasBom) {
[System.IO.File]::WriteAllText($f.FullName, $mod, New-Object System.Text.UTF8Encoding($true))
} else {
[System.IO.File]::WriteAllText($f.FullName, $mod, New-Object System.Text.UTF8Encoding($false))
}
Write-Host "[UPDATED] $($f.FullName): $fileChanges changes"
$totalChanges += $fileChanges
}
}

Write-Host "DONE. Total changes: $totalChanges"
