[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$ZipPath,
    [Parameter(Mandatory = $true)]
    [string]$ExpectedSha256,
    [string]$TargetDirectory,
    [switch]$AllowNewSystemImports,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $TargetDirectory) {
    $TargetDirectory = Join-Path $repoRoot 'QKeyMapper\SDL3'
}
$TargetDirectory = [IO.Path]::GetFullPath($TargetDirectory)
$workspacePrefix = [IO.Path]::GetFullPath($repoRoot).TrimEnd('\') + '\'
if (-not $TargetDirectory.StartsWith($workspacePrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw "TargetDirectory must be inside the repository: $TargetDirectory"
}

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

$stagingRoot = Join-Path $repoRoot ('out\sdl3_upgrade_staging\' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $stagingRoot | Out-Null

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

    # Replace trimmed SDK directories cleanly so removed headers or stale binaries never linger.
    foreach ($sub in @('include\SDL3', 'lib\x64', 'lib\x86')) {
        $dest = Join-Path $TargetDirectory $sub
        if (Test-Path -LiteralPath $dest) {
            Remove-Item -LiteralPath $dest -Recurse -Force
        }
        New-Item -ItemType Directory -Force -Path $dest | Out-Null
    }

    Copy-Item -Path (Join-Path $sdkRoot.FullName 'include\SDL3\*') -Destination (Join-Path $TargetDirectory 'include\SDL3') -Recurse -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x64\SDL3.dll') -Destination (Join-Path $TargetDirectory 'lib\x64\SDL3.dll') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x64\SDL3.lib') -Destination (Join-Path $TargetDirectory 'lib\x64\SDL3.lib') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x86\SDL3.dll') -Destination (Join-Path $TargetDirectory 'lib\x86\SDL3.dll') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'lib\x86\SDL3.lib') -Destination (Join-Path $TargetDirectory 'lib\x86\SDL3.lib') -Force
    Copy-Item -LiteralPath (Join-Path $sdkRoot.FullName 'LICENSE.txt') -Destination (Join-Path $TargetDirectory 'LICENSE.txt') -Force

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
    [IO.File]::WriteAllText((Join-Path $TargetDirectory 'VERSION.txt'), $versionContent, (New-Object System.Text.UTF8Encoding($false)))

    Write-Host "[DONE] Updated $TargetDirectory to SDL3 $detectedVersion"
}
finally {
    if (Test-Path -LiteralPath $stagingRoot) {
        Remove-Item -LiteralPath $stagingRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}
