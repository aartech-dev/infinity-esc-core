# tools/Rename-InfinityNamespace.Fast.ps1
# Normalize namespaces:
#   inf_esc[::X]  -> inf_esc[::X]
#   inf_esc[::X]   -> inf_esc[::X]
# Does NOT touch #include lines. Recursive and verbose counters.
# All comments are in English.

param(
    [Parameter(Mandatory=$false)][string]$Root=".",
    [switch]$WhatIf
)

Write-Host "Scanning recursively under: $Root"

$extSet = @('.hpp','.h','.cpp','.c','.ipp','.tpp')
$excludeDirs = @(
    '.git','build','out','dist','artifacts',
    'cmake-build','cmake-build-debug','cmake-build-release',
    '.idea','.vscode'
)

function Has-ExcludedSegment([string]$Path) {
    foreach ($d in $excludeDirs) {
        $rx = "(?i)(^|[\\/])" + [Regex]::Escape($d) + "([\\/]|$)"
        if ($Path -match $rx) { return $true }
    }
    return $false
}

# Collect files recursively
$files = Get-ChildItem -Path $Root -Recurse -File |
        Where-Object { $extSet -contains $_.Extension.ToLower() -and -not (Has-ExcludedSegment $_.FullName) }

if ($files.Count -eq 0) {
    Write-Host "No source files matched under $Root"
    exit 0
}

Write-Host ("Files to scan: {0}" -f $files.Count)

# Regexes (allow arbitrary spaces around '::')
# 1) ::inf_esc::Something  -> ::inf_esc::Something
# 2) ::inf_esc             -> ::inf_esc
# 3) inf_esc::Something    -> inf_esc::Something
# 4) inf_esc               -> inf_esc
# 5) ::inf_esc::Something   -> ::inf_esc::Something
# 6) ::inf_esc              -> ::inf_esc
# 7) inf_esc::Something     -> inf_esc::Something
# 8) inf_esc                -> inf_esc
$rules = @(
    @{ Rx = '::\s*infinity\s*::\s*esc\s*::'; To = '::inf_esc::' }
    @{ Rx = '::\s*infinity\s*::\s*esc\b';   To = '::inf_esc'    }

    @{ Rx = '(?<!:)\binfinity\s*::\s*esc\s*::'; To = 'inf_esc::' }
    @{ Rx = '(?<!:)\binfinity\s*::\s*esc\b';    To = 'inf_esc'    }

    @{ Rx = '::\s*inf_esc\s*::'; To = '::inf_esc::' }
    @{ Rx = '::\s*inf_esc\b';    To = '::inf_esc'    }

    @{ Rx = '(?<!:)\binf_esc\s*::'; To = 'inf_esc::' }
    @{ Rx = '(?<!:)\binf_esc\b';    To = 'inf_esc'    }

# Namespace declarations and using namespace (with optional qualifiers)
    @{ Rx = '\bnamespace\s+infinity\s*::\s*esc\b';         To = 'namespace inf_esc' }
    @{ Rx = '\bnamespace\s+inf_esc\b';               To = 'namespace inf_esc' }
    @{ Rx = '\busing\s+namespace\s+infinity\s*::\s*esc\b'; To = 'using namespace inf_esc' }
    @{ Rx = '\busing\s+namespace\s+inf_esc\b';        To = 'using namespace inf_esc' }

# Namespace alias lines like: namespace hal = ::inf_esc::hal;
    @{ Rx = '=\s*::\s*infinity\s*::\s*esc\s*::\s*(hal|drv|hw)\b'; To = '= ::inf_esc::$1' }
    @{ Rx = '=\s*::\s*inf_esc\s*::\s*(hal|drv|hw)\b';        To = '= ::inf_esc::$1' }
)

[int]$totalFilesChanged = 0
[int]$totalReplacements = 0
$utf8NoBom = [System.Text.UTF8Encoding]::new($false)

foreach ($f in $files) {
    $orig = [System.IO.File]::ReadAllText($f.FullName)
    $mod  = $orig
    [int]$changesThisFile = 0

    # Process per line to skip #include rows safely
    $lines = $mod -split "(\r?\n)"
    for ($i=0; $i -lt $lines.Length; $i+=2) {
        $line = $lines[$i]
        if ($null -eq $line) { continue }

        # Skip include lines
        if ($line -match '^\s*#\s*include\b') { continue }

        foreach ($rule in $rules) {
            $before = $line
            $line = [Regex]::Replace($line, $rule.Rx, $rule.To)
            if ($line -ne $before) {
                $delta = ([Regex]::Matches($before, $rule.Rx)).Count
                $changesThisFile += $delta
            }
        }
        $lines[$i] = $line
    }

    if ($changesThisFile -gt 0) {
        $newText = ($lines -join '')
        if ($WhatIf) {
            Write-Host "[DRY-RUN] $($f.FullName): $changesThisFile changes"
        } else {
            [System.IO.File]::WriteAllText($f.FullName, $newText, $utf8NoBom)
            Write-Host "[UPDATED]  $($f.FullName): $changesThisFile changes"
        }
        $totalFilesChanged++
        $totalReplacements += $changesThisFile
    }
}

if ($WhatIf) {
    Write-Host "DRY RUN DONE. Files to change: $totalFilesChanged, total replacements: $totalReplacements"
} else {
    Write-Host "DONE. Files changed: $totalFilesChanged, total replacements: $totalReplacements"
}
