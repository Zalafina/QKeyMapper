[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$ZipPath,
    [Parameter(Mandatory = $true)]
    [string]$ExpectedSha256,
    [string]$TargetDirectory,
    [switch]$AllowNewSystemImports,
    [switch]$DryRun,
    [switch]$SimulateStageFailure
)

$ErrorActionPreference = 'Stop'

function Assert-NoReparsePointOnChain {
    param(
        [string]$BasePath,
        [string]$FullPath
    )

    $baseFull = [IO.Path]::GetFullPath($BasePath).TrimEnd('\')
    $targetFull = [IO.Path]::GetFullPath($FullPath).TrimEnd('\')
    if (-not ($targetFull.Equals($baseFull, [StringComparison]::OrdinalIgnoreCase) -or
              $targetFull.StartsWith($baseFull + '\', [StringComparison]::OrdinalIgnoreCase))) {
        throw "Path escapes allowed root ($baseFull): $targetFull"
    }

    $current = $baseFull
    if (Test-Path -LiteralPath $current) {
        $item = Get-Item -LiteralPath $current -Force
        if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Refusing reparse point on root path: $current"
        }
    }

    if ($targetFull.Length -gt $baseFull.Length) {
        $rel = $targetFull.Substring($baseFull.Length + 1)
        foreach ($segment in $rel.Split('\', [StringSplitOptions]::RemoveEmptyEntries)) {
            $current = Join-Path $current $segment
            if (Test-Path -LiteralPath $current) {
                $item = Get-Item -LiteralPath $current -Force
                if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                    throw "Refusing reparse point / junction / symlink on path: $current"
                }
            }
        }
    }
}

function Assert-ValidSdl3TargetContents {
    param([string]$TargetPath)

    if (-not (Test-Path -LiteralPath $TargetPath)) {
        return
    }
    $targetItem = Get-Item -LiteralPath $TargetPath -Force
    if (-not $targetItem.PSIsContainer) {
        throw "Target path exists and is not a directory: $TargetPath"
    }
    if (($targetItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "Refusing reparse point target directory: $TargetPath"
    }

    # Non-following BFS walk so nested reparse points/junctions at any depth are rejected safely.
    $pendingDirs = [System.Collections.Generic.Queue[string]]::new()
    $pendingDirs.Enqueue($TargetPath)
    while ($pendingDirs.Count -gt 0) {
        $dir = $pendingDirs.Dequeue()
        foreach ($entry in @(Get-ChildItem -LiteralPath $dir -Force)) {
            if (($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Refusing reparse point inside target directory: $($entry.FullName)"
            }
            if ($entry.PSIsContainer) {
                $pendingDirs.Enqueue($entry.FullName)
            }
        }
    }

    $children = @(Get-ChildItem -LiteralPath $TargetPath -Force)
    if ($children.Count -eq 0) {
        return
    }

    $allowedTopLevel = @('include', 'lib', 'LICENSE.txt', 'VERSION.txt')
    foreach ($child in $children) {
        $isAllowed = $allowedTopLevel | Where-Object { $_.Equals($child.Name, [StringComparison]::OrdinalIgnoreCase) }
        if (-not $isAllowed) {
            throw "Refusing target containing unexpected entry '$($child.Name)': $TargetPath"
        }
    }

    $hasSdlHeader = Test-Path -LiteralPath (Join-Path $TargetPath 'include\SDL3\SDL.h') -PathType Leaf
    $hasVersionFile = Test-Path -LiteralPath (Join-Path $TargetPath 'VERSION.txt') -PathType Leaf
    if (-not ($hasSdlHeader -or $hasVersionFile)) {
        throw "Refusing non-empty directory that does not look like an SDL3 SDK folder: $TargetPath"
    }
}

$repoRoot = [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot)).TrimEnd('\')
$canonicalSdkTarget = [IO.Path]::GetFullPath((Join-Path $repoRoot 'QKeyMapper\SDL3')).TrimEnd('\')
$allowedOutRoot = [IO.Path]::GetFullPath((Join-Path $repoRoot 'out')).TrimEnd('\')

if (-not $TargetDirectory) {
    $TargetDirectory = $canonicalSdkTarget
}
$TargetDirectory = [IO.Path]::GetFullPath($TargetDirectory).TrimEnd('\')

$isCanonicalTarget = $TargetDirectory.Equals($canonicalSdkTarget, [StringComparison]::OrdinalIgnoreCase)
$isIsolatedOutTarget = $TargetDirectory.StartsWith($allowedOutRoot + '\', [StringComparison]::OrdinalIgnoreCase)
if (-not ($isCanonicalTarget -or $isIsolatedOutTarget)) {
    throw "Refusing TargetDirectory '$TargetDirectory'. Only the fixed repository SDK directory ('$canonicalSdkTarget') or an isolated test directory under '$allowedOutRoot\' is permitted."
}
if ($SimulateStageFailure -and -not $isIsolatedOutTarget) {
    throw '-SimulateStageFailure is only allowed for isolated test directories under out\.'
}

Assert-NoReparsePointOnChain -BasePath $repoRoot -FullPath $TargetDirectory
Assert-ValidSdl3TargetContents -TargetPath $TargetDirectory

if (-not (Test-Path -LiteralPath $ZipPath -PathType Leaf)) {
    throw "SDL3 VC archive not found: $ZipPath"
}
$resolvedZip = (Resolve-Path -LiteralPath $ZipPath).Path

$expectedHashNorm = $ExpectedSha256.Trim().ToLowerInvariant()
if ($expectedHashNorm -notmatch '^[0-9a-f]{64}$') {
    throw "ExpectedSha256 must be a 64-character hex SHA-256 digest: $ExpectedSha256"
}

$actualHashNorm = (Get-FileHash -LiteralPath $resolvedZip -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actualHashNorm -ne $expectedHashNorm) {
    throw "SHA-256 mismatch for $resolvedZip. Expected=$expectedHashNorm Actual=$actualHashNorm"
}
Write-Host "[OK] SHA-256 verified: $actualHashNorm"

function Read-PeInspection {
    param([string]$DllPath)

    $bytes = [IO.File]::ReadAllBytes($DllPath)
    if ($bytes.Length -lt 0x100 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) {
        throw "Not a valid PE binary: $DllPath"
    }
    $peOffset = [BitConverter]::ToInt32($bytes, 0x3C)
    if ($peOffset -lt 0 -or $peOffset + 24 -gt $bytes.Length) {
        throw "Invalid PE header offset in $DllPath"
    }
    if ($bytes[$peOffset] -ne 0x50 -or $bytes[$peOffset + 1] -ne 0x45 -or $bytes[$peOffset + 2] -ne 0 -or $bytes[$peOffset + 3] -ne 0) {
        throw "Missing PE signature in $DllPath"
    }

    $machine = [BitConverter]::ToUInt16($bytes, $peOffset + 4)
    $numSections = [BitConverter]::ToUInt16($bytes, $peOffset + 6)
    $optHeaderSize = [BitConverter]::ToUInt16($bytes, $peOffset + 20)
    $optOffset = $peOffset + 24
    $magic = [BitConverter]::ToUInt16($bytes, $optOffset)

    $osMajor = [BitConverter]::ToUInt16($bytes, $optOffset + 40)
    $osMinor = [BitConverter]::ToUInt16($bytes, $optOffset + 42)
    $subsysMajor = [BitConverter]::ToUInt16($bytes, $optOffset + 48)
    $subsysMinor = [BitConverter]::ToUInt16($bytes, $optOffset + 50)

    $dataDirOffset = if ($magic -eq 0x20B) { $optOffset + 112 } elseif ($magic -eq 0x10B) { $optOffset + 96 } else { throw "Unknown PE optional magic 0x$($magic.ToString('X')) in $DllPath" }
    $importDirRva = [BitConverter]::ToUInt32($bytes, $dataDirOffset + 8)

    $sectionOffset = $optOffset + $optHeaderSize
    $sections = @()
    for ($i = 0; $i -lt $numSections; ++$i) {
        $off = $sectionOffset + ($i * 40)
        $sections += [PSCustomObject]@{
            VirtualSize = [BitConverter]::ToUInt32($bytes, $off + 8)
            VirtualAddress = [BitConverter]::ToUInt32($bytes, $off + 12)
            RawSize = [BitConverter]::ToUInt32($bytes, $off + 16)
            RawPointer = [BitConverter]::ToUInt32($bytes, $off + 20)
        }
    }

    $rvaToOffset = {
        param([uint32]$Rva)
        foreach ($sec in $sections) {
            $span = [Math]::Max($sec.VirtualSize, $sec.RawSize)
            if ($Rva -ge $sec.VirtualAddress -and $Rva -lt ($sec.VirtualAddress + $span)) {
                return [int]($sec.RawPointer + ($Rva - $sec.VirtualAddress))
            }
        }
        return -1
    }

    $imports = [System.Collections.Generic.List[string]]::new()
    if ($importDirRva -ne 0) {
        $impOff = & $rvaToOffset $importDirRva
        if ($impOff -lt 0) { throw "Unable to resolve import table RVA in $DllPath" }
        while ($impOff + 20 -le $bytes.Length) {
            $origFirstThunk = [BitConverter]::ToUInt32($bytes, $impOff)
            $timeDateStamp = [BitConverter]::ToUInt32($bytes, $impOff + 4)
            $forwarderChain = [BitConverter]::ToUInt32($bytes, $impOff + 8)
            $nameRva = [BitConverter]::ToUInt32($bytes, $impOff + 12)
            $firstThunk = [BitConverter]::ToUInt32($bytes, $impOff + 16)
            if ($origFirstThunk -eq 0 -and $timeDateStamp -eq 0 -and $forwarderChain -eq 0 -and $nameRva -eq 0 -and $firstThunk -eq 0) {
                break
            }
            $nameOff = & $rvaToOffset $nameRva
            if ($nameOff -ge 0) {
                $endOff = $nameOff
                while ($endOff -lt $bytes.Length -and $bytes[$endOff] -ne 0) { ++$endOff }
                $dllName = [Text.Encoding]::ASCII.GetString($bytes, $nameOff, $endOff - $nameOff)
                if ($dllName) { $imports.Add($dllName) }
            }
            $impOff += 20
        }
    }

    return [PSCustomObject]@{
        Path = $DllPath
        Machine = ('0x{0:X4}' -f $machine)
        OsVersion = "$osMajor.$osMinor"
        SubsystemVersion = "$subsysMajor.$subsysMinor"
        Imports = @($imports | Sort-Object -Unique)
    }
}

$baselineImports = @(
    'ADVAPI32.dll', 'GDI32.dll', 'IMM32.dll', 'KERNEL32.dll',
    'OLEAUT32.dll', 'SETUPAPI.dll', 'SHELL32.dll', 'USER32.dll',
    'VERSION.dll', 'WINMM.dll', 'ole32.dll'
)

$runToken = [Guid]::NewGuid().ToString('N')
$stagingRoot = Join-Path $repoRoot ('out\sdl3_upgrade_staging\' + $runToken)
New-Item -ItemType Directory -Force -Path $stagingRoot | Out-Null

$preparedDir = $null
$backupDir = $null

try {
    Expand-Archive -LiteralPath $resolvedZip -DestinationPath $stagingRoot -Force
    $sdkRoot = Get-ChildItem -LiteralPath $stagingRoot -Directory | Where-Object {
        (Test-Path -LiteralPath (Join-Path $_.FullName 'include\SDL3\SDL_version.h')) -and
        (Test-Path -LiteralPath (Join-Path $_.FullName 'lib\x64\SDL3.dll'))
    } | Select-Object -First 1
    if (-not $sdkRoot) {
        if (Test-Path -LiteralPath (Join-Path $stagingRoot 'include\SDL3\SDL_version.h')) {
            $sdkRoot = Get-Item -LiteralPath $stagingRoot
        } else {
            throw "Could not locate SDL3 SDK root (include/SDL3/SDL_version.h + lib/x64/SDL3.dll) in $resolvedZip"
        }
    }

    $versionHeader = Get-Content -Raw -LiteralPath (Join-Path $sdkRoot.FullName 'include\SDL3\SDL_version.h')
    $maj = [regex]::Match($versionHeader, '(?m)^#define\s+SDL_MAJOR_VERSION\s+(\d+)').Groups[1].Value
    $min = [regex]::Match($versionHeader, '(?m)^#define\s+SDL_MINOR_VERSION\s+(\d+)').Groups[1].Value
    $mic = [regex]::Match($versionHeader, '(?m)^#define\s+SDL_MICRO_VERSION\s+(\d+)').Groups[1].Value
    if (-not $maj -or -not $min -or -not $mic) {
        throw 'Failed to parse SDL_MAJOR/MINOR/MICRO_VERSION from SDL_version.h'
    }
    $detectedVersion = "$maj.$min.$mic"
    Write-Host "[OK] Detected SDL3 header version: $detectedVersion"

    $requiredFiles = @(
        'include\SDL3\SDL.h',
        'lib\x64\SDL3.dll',
        'lib\x64\SDL3.lib',
        'lib\x86\SDL3.dll',
        'lib\x86\SDL3.lib',
        'LICENSE.txt'
    )
    foreach ($rel in $requiredFiles) {
        $full = Join-Path $sdkRoot.FullName $rel
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
            throw "Missing required SDK file in archive: $rel"
        }
    }

    $peX64 = Read-PeInspection (Join-Path $sdkRoot.FullName 'lib\x64\SDL3.dll')
    $peX86 = Read-PeInspection (Join-Path $sdkRoot.FullName 'lib\x86\SDL3.dll')

    if ($peX64.Machine -ne '0x8664') { throw "x64 SDL3.dll machine mismatch: $($peX64.Machine)" }
    if ($peX86.Machine -ne '0x014C') { throw "x86 SDL3.dll machine mismatch: $($peX86.Machine)" }

    foreach ($pe in @($peX64, $peX86)) {
        Write-Host ("[PE] {0}: Machine={1}, OS={2}, Subsystem={3}, Imports({4})={5}" -f `
            (Split-Path -Leaf (Split-Path -Parent $pe.Path)), $pe.Machine, $pe.OsVersion, $pe.SubsystemVersion,
            $pe.Imports.Count, ($pe.Imports -join ', '))
        foreach ($imp in $pe.Imports) {
            if ($imp -match '^(?i)(vcruntime|msvcp|ucrtbase|api-ms-win-crt)') {
                throw "Forbidden CRT dependency detected in $($pe.Path): $imp"
            }
            $isBaseline = $baselineImports | Where-Object { $_.Equals($imp, [StringComparison]::OrdinalIgnoreCase) }
            if (-not $isBaseline -and -not $AllowNewSystemImports) {
                throw "New static DLL import detected in $($pe.Path): $imp (review and pass -AllowNewSystemImports if approved)"
            }
        }
    }

    $newHeaders = @(Get-ChildItem -LiteralPath (Join-Path $sdkRoot.FullName 'include\SDL3') -Filter '*.h' -File | ForEach-Object { $_.Name } | Sort-Object)
    $oldHeaders = if (Test-Path -LiteralPath (Join-Path $TargetDirectory 'include\SDL3')) {
        @(Get-ChildItem -LiteralPath (Join-Path $TargetDirectory 'include\SDL3') -Filter '*.h' -File | ForEach-Object { $_.Name } | Sort-Object)
    } else {
        @()
    }
    $addedHeaders = @($newHeaders | Where-Object { $_ -notin $oldHeaders })
    $removedHeaders = @($oldHeaders | Where-Object { $_ -notin $newHeaders })
    Write-Host "[DIFF] Headers: total=$($newHeaders.Count), added=$($addedHeaders.Count), removed=$($removedHeaders.Count)"
    if ($addedHeaders.Count -gt 0) { Write-Host "  Added:   $($addedHeaders -join ', ')" }
    if ($removedHeaders.Count -gt 0) { Write-Host "  Removed: $($removedHeaders -join ', ')" }

    if ($DryRun) {
        Write-Host "[DRY-RUN] Validation succeeded; no files were modified under $TargetDirectory"
        return
    }

    # Prepare the complete replacement SDK tree in a sibling directory on the same volume
    # before touching TargetDirectory so mid-copy errors never corrupt the existing SDK.
    $targetParent = Split-Path -Parent $TargetDirectory
    if (-not (Test-Path -LiteralPath $targetParent)) {
        New-Item -ItemType Directory -Force -Path $targetParent | Out-Null
    }
    Assert-NoReparsePointOnChain -BasePath $repoRoot -FullPath $targetParent

    $preparedDir = Join-Path $targetParent ('.sdl3_prepared_' + $runToken)
    $backupDir = Join-Path $targetParent ('.sdl3_backup_' + $runToken)
    foreach ($sub in @('include\SDL3', 'lib\x64', 'lib\x86')) {
        New-Item -ItemType Directory -Force -Path (Join-Path $preparedDir $sub) | Out-Null
    }

    Copy-Item -Path (Join-Path $sdkRoot.FullName 'include\SDL3\*') -Destination (Join-Path $preparedDir 'include\SDL3') -Recurse -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x64\SDL3.dll') -Destination (Join-Path $preparedDir 'lib\x64\SDL3.dll') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x64\SDL3.lib') -Destination (Join-Path $preparedDir 'lib\x64\SDL3.lib') -Force
    if ($SimulateStageFailure) {
        throw 'Simulated mid-copy staging failure (test fault injection).'
    }
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x86\SDL3.dll') -Destination (Join-Path $preparedDir 'lib\x86\SDL3.dll') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x86\SDL3.lib') -Destination (Join-Path $preparedDir 'lib\x86\SDL3.lib') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'LICENSE.txt') -Destination (Join-Path $preparedDir 'LICENSE.txt') -Force

    $archiveName = [IO.Path]::GetFileName($resolvedZip)
    $versionLines = @(
        "SDL3 $detectedVersion (official VC development package)"
        "Source: $archiveName"
        "SHA-256: $actualHashNorm"
        "x64 PE: Machine=$($peX64.Machine), OS=$($peX64.OsVersion), Subsystem=$($peX64.SubsystemVersion), Imports=$($peX64.Imports.Count)"
        "x86 PE: Machine=$($peX86.Machine), OS=$($peX86.OsVersion), Subsystem=$($peX86.SubsystemVersion), Imports=$($peX86.Imports.Count)"
        ""
    )
    $versionContent = ($versionLines -join "`n")
    [IO.File]::WriteAllText((Join-Path $preparedDir 'VERSION.txt'), $versionContent, (New-Object System.Text.UTF8Encoding($false)))

    foreach ($rel in ($requiredFiles + @('VERSION.txt'))) {
        if (-not (Test-Path -LiteralPath (Join-Path $preparedDir $rel) -PathType Leaf)) {
            throw "Prepared SDK missing required file before swap: $rel"
        }
    }

    # Transactional same-volume atomic directory rename via Win32 MoveFileW ([IO.Directory]::Move)
    # with rollback on failure. Avoids PowerShell Move-Item's partial file-by-file fallback.
    $hadOriginalTarget = Test-Path -LiteralPath $TargetDirectory
    if ($hadOriginalTarget) {
        [System.IO.Directory]::Move($TargetDirectory, $backupDir)
    }
    try {
        [System.IO.Directory]::Move($preparedDir, $TargetDirectory)
        $preparedDir = $null
    }
    catch {
        if ($hadOriginalTarget -and (Test-Path -LiteralPath $backupDir) -and -not (Test-Path -LiteralPath $TargetDirectory)) {
            try {
                [System.IO.Directory]::Move($backupDir, $TargetDirectory)
            }
            catch {
                Write-Warning "Failed to roll back $backupDir to $TargetDirectory : $_"
            }
        }
        throw
    }

    if ($hadOriginalTarget -and (Test-Path -LiteralPath $backupDir)) {
        Remove-Item -LiteralPath $backupDir -Recurse -Force
        $backupDir = $null
    }

    Write-Host "[DONE] Atomically replaced $TargetDirectory with SDL3 $detectedVersion"
}
finally {
    foreach ($tempDir in @($stagingRoot, $preparedDir)) {
        if ($tempDir -and (Test-Path -LiteralPath $tempDir)) {
            Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
}
