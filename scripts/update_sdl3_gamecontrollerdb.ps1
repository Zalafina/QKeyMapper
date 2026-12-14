#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$SourceFile,

    [string]$LicenseFile,

    [string]$ExpectedSha256,

    [string]$SourceUrl = 'https://github.com/mdqinc/SDL_GameControllerDB',

    [string]$SourceCommit = 'unknown',

    [string]$SourceDate = 'unknown',

    [string]$SdlDllPath,

    [string]$TargetFile,

    [string]$TargetLicenseFile,

    [switch]$DryRun
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$canonicalTargetFile = [IO.Path]::GetFullPath((Join-Path $repoRoot 'QKeyMapper\gamepad\gamecontrollerdb_windows.txt'))
$canonicalLicenseFile = [IO.Path]::GetFullPath((Join-Path $repoRoot 'QKeyMapper\gamepad\SDL_GameControllerDB-LICENSE.txt'))
$canonicalSdlDll = [IO.Path]::GetFullPath((Join-Path $repoRoot 'QKeyMapper\SDL3\lib\x64\SDL3.dll'))
$allowedOutPrefix = [IO.Path]::GetFullPath((Join-Path $repoRoot 'out')).TrimEnd('\') + '\'

if (-not $SdlDllPath) {
    $SdlDllPath = $canonicalSdlDll
} else {
    $SdlDllPath = [IO.Path]::GetFullPath($SdlDllPath)
}
if (-not $TargetFile) {
    $TargetFile = $canonicalTargetFile
} else {
    $TargetFile = [IO.Path]::GetFullPath($TargetFile)
}
if (-not $TargetLicenseFile) {
    $TargetLicenseFile = $canonicalLicenseFile
} else {
    $TargetLicenseFile = [IO.Path]::GetFullPath($TargetLicenseFile)
}

function Assert-NoReparsePointOnChain {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$StopAtRoot
    )
    $rootNorm = [IO.Path]::GetFullPath($StopAtRoot).TrimEnd('\')
    $cursor = [IO.Path]::GetFullPath($Path).TrimEnd('\')
    while ($cursor -and $cursor.Length -ge $rootNorm.Length) {
        if (Test-Path -LiteralPath $cursor) {
            $item = Get-Item -LiteralPath $cursor -Force
            if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Refusing to operate through a reparse point / junction / symlink: $cursor"
            }
        }
        if ($cursor.Equals($rootNorm, [StringComparison]::OrdinalIgnoreCase)) {
            break
        }
        $parent = Split-Path -Parent $cursor
        if (-not $parent -or $parent -eq $cursor) { break }
        $cursor = $parent
    }
}

function Assert-AllowedOutputFile {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$CanonicalPath
    )
    $isCanonical = $Path.Equals($CanonicalPath, [StringComparison]::OrdinalIgnoreCase)
    $isIsolatedOut = $Path.StartsWith($allowedOutPrefix, [StringComparison]::OrdinalIgnoreCase)
    if (-not $isCanonical -and -not $isIsolatedOut) {
        throw "Target path is locked to '$CanonicalPath' (or an isolated test path under '$allowedOutPrefix'). Refused: $Path"
    }
    Assert-NoReparsePointOnChain -Path $Path -StopAtRoot $repoRoot
}

function Write-Utf8NoBomLf {
    param(
        [Parameter(Mandatory = $true)][string]$Destination,
        [Parameter(Mandatory = $true)][string]$Text
    )
    $parent = Split-Path -Parent $Destination
    if (-not (Test-Path -LiteralPath $parent -PathType Container)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }
    $normalized = $Text.Replace("`r`n", "`n").Replace("`r", "`n")
    if (-not $normalized.EndsWith("`n")) {
        $normalized += "`n"
    }
    $tempPath = Join-Path $parent (".tmp_" + [IO.Path]::GetFileName($Destination) + "_" + [Guid]::NewGuid().ToString('N'))
    $utf8NoBom = [Text.UTF8Encoding]::new($false)
    try {
        [IO.File]::WriteAllText($tempPath, $normalized, $utf8NoBom)
        [IO.File]::Move($tempPath, $Destination, $true)
    } finally {
        if (Test-Path -LiteralPath $tempPath) {
            Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
        }
    }
}

function Get-Sdl3BuiltInMappings {
    param([Parameter(Mandatory = $true)][string]$DllPath)

    if (-not ([System.Management.Automation.PSTypeName]'QkmSdl3DbQuery').Type) {
        Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public static class QkmSdl3DbQuery {
    private const uint SDL_INIT_GAMEPAD = 0x00002000u;

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr LoadLibraryExW(string lpLibFileName, IntPtr hFile, uint dwFlags);

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
    private static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool FreeLibrary(IntPtr hModule);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    private delegate bool SdlInitDelegate(uint flags);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void SdlQuitDelegate();

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int SdlGetVersionDelegate();

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate IntPtr SdlGetGamepadMappingsDelegate(out int count);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void SdlFreeDelegate(IntPtr ptr);

    public sealed class Result {
        public string Version { get; set; }
        public string[] Mappings { get; set; }
    }

    public static Result Query(string dllPath) {
        IntPtr module = LoadLibraryExW(dllPath, IntPtr.Zero, 0);
        if (module == IntPtr.Zero) {
            throw new InvalidOperationException("LoadLibraryExW failed for SDL3.dll (Win32 error " + Marshal.GetLastWin32Error() + "): " + dllPath);
        }
        bool initialized = false;
        SdlQuitDelegate sdlQuit = null;
        try {
            var sdlInit = Marshal.GetDelegateForFunctionPointer<SdlInitDelegate>(RequireProc(module, "SDL_Init"));
            sdlQuit = Marshal.GetDelegateForFunctionPointer<SdlQuitDelegate>(RequireProc(module, "SDL_Quit"));
            var sdlGetVersion = Marshal.GetDelegateForFunctionPointer<SdlGetVersionDelegate>(RequireProc(module, "SDL_GetVersion"));
            var sdlGetMappings = Marshal.GetDelegateForFunctionPointer<SdlGetGamepadMappingsDelegate>(RequireProc(module, "SDL_GetGamepadMappings"));
            var sdlFree = Marshal.GetDelegateForFunctionPointer<SdlFreeDelegate>(RequireProc(module, "SDL_free"));

            int v = sdlGetVersion();
            int major = v / 1000000;
            int minor = (v / 1000) % 1000;
            int micro = v % 1000;

            if (!sdlInit(SDL_INIT_GAMEPAD)) {
                throw new InvalidOperationException("SDL_Init(SDL_INIT_GAMEPAD) failed.");
            }
            initialized = true;

            int count = 0;
            IntPtr arrayPtr = sdlGetMappings(out count);
            var list = new List<string>(Math.Max(count, 0));
            if (arrayPtr != IntPtr.Zero) {
                try {
                    for (int i = 0; i < count; ++i) {
                        IntPtr itemPtr = Marshal.ReadIntPtr(arrayPtr, i * IntPtr.Size);
                        if (itemPtr != IntPtr.Zero) {
                            string s = Marshal.PtrToStringUTF8(itemPtr);
                            if (!string.IsNullOrEmpty(s)) {
                                list.Add(s);
                            }
                        }
                    }
                } finally {
                    sdlFree(arrayPtr);
                }
            }

            return new Result {
                Version = major + "." + minor + "." + micro,
                Mappings = list.ToArray()
            };
        } finally {
            if (initialized && sdlQuit != null) {
                sdlQuit();
            }
            FreeLibrary(module);
        }
    }

    private static IntPtr RequireProc(IntPtr module, string name) {
        IntPtr p = GetProcAddress(module, name);
        if (p == IntPtr.Zero) {
            throw new InvalidOperationException("Missing export in SDL3.dll: " + name);
        }
        return p;
    }
}
'@
    }

    return [QkmSdl3DbQuery]::Query($DllPath)
}

function ConvertTo-ZeroCrcGuid {
    param([Parameter(Mandatory = $true)][string]$GuidLower)
    if ($GuidLower.Length -eq 32) {
        return $GuidLower.Substring(0, 4) + '0000' + $GuidLower.Substring(8)
    }
    return $GuidLower
}

if (-not (Test-Path -LiteralPath $SourceFile -PathType Leaf)) {
    throw "Source gamecontrollerdb.txt not found: $SourceFile"
}
if (-not (Test-Path -LiteralPath $SdlDllPath -PathType Leaf)) {
    throw "SDL3.dll not found: $SdlDllPath"
}
Assert-AllowedOutputFile -Path $TargetFile -CanonicalPath $canonicalTargetFile
if ($LicenseFile) {
    if (-not (Test-Path -LiteralPath $LicenseFile -PathType Leaf)) {
        throw "Source license file not found: $LicenseFile"
    }
    Assert-AllowedOutputFile -Path $TargetLicenseFile -CanonicalPath $canonicalLicenseFile
}

$sourceFullPath = (Resolve-Path -LiteralPath $SourceFile).Path
$actualSha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $sourceFullPath).Hash.ToLowerInvariant()
Write-Host "Source file : $sourceFullPath"
Write-Host "SHA-256     : $actualSha256"

if ($ExpectedSha256) {
    $expectedNorm = $ExpectedSha256.Trim().ToLowerInvariant()
    if ($expectedNorm -notmatch '^[0-9a-f]{64}$') {
        throw "Invalid ExpectedSha256 format: $ExpectedSha256"
    }
    if ($actualSha256 -ne $expectedNorm) {
        throw "SHA-256 mismatch! Expected=$expectedNorm Actual=$actualSha256"
    }
    Write-Host "SHA-256 check: PASSED"
}

$sdlInfo = Get-Sdl3BuiltInMappings -DllPath $SdlDllPath
$sdlVersion = $sdlInfo.Version
$builtinExact = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$builtinNoCrc = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($entry in $sdlInfo.Mappings) {
    $comma = $entry.IndexOf(',')
    if ($comma -le 0) { continue }
    $guid = $entry.Substring(0, $comma).Trim().ToLowerInvariant()
    if ($guid -match '^[0-9a-f]{32}$') {
        [void]$builtinExact.Add($guid)
        [void]$builtinNoCrc.Add((ConvertTo-ZeroCrcGuid $guid))
    }
}

Write-Host "SDL3 runtime version       : $sdlVersion ($SdlDllPath)"
Write-Host "SDL3 built-in mappings     : $($sdlInfo.Mappings.Count) (unique 32-hex GUIDs: $($builtinExact.Count))"

$rawText = [IO.File]::ReadAllText($sourceFullPath, [Text.UTF8Encoding]::new($false))
if ($rawText.Length -gt 0 -and $rawText[0] -eq [char]0xFEFF) {
    $rawText = $rawText.Substring(1)
}
$rawLines = $rawText -split "`r?`n"

$windowsTotal = 0
$skippedNonGuid = 0
$skippedDuplicate = 0
$skippedBuiltinOverlap = 0
$skippedCrcCollision = 0
$seenUpstream = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$supplementalLines = [System.Collections.Generic.List[string]]::new()

foreach ($line in $rawLines) {
    $trimmed = $line.Trim()
    if (-not $trimmed -or $trimmed.StartsWith('#')) { continue }
    if ($trimmed -notmatch '(?:^|,)platform:Windows(?:,|$)') { continue }
    $windowsTotal++

    $firstComma = $trimmed.IndexOf(',')
    if ($firstComma -le 0) {
        $skippedNonGuid++
        continue
    }
    $guid = $trimmed.Substring(0, $firstComma).Trim().ToLowerInvariant()
    if ($guid -notmatch '^[0-9a-f]{32}$') {
        # Skip generic driver-wide entries such as "xinput,..." or "default,..." so SDL3 defaults stay intact.
        $skippedNonGuid++
        continue
    }
    $secondComma = $trimmed.IndexOf(',', $firstComma + 1)
    if ($secondComma -le $firstComma + 1 -or $secondComma -ge $trimmed.Length - 1) {
        $skippedNonGuid++
        continue
    }

    if (-not $seenUpstream.Add($guid)) {
        $skippedDuplicate++
        continue
    }
    if ($builtinExact.Contains($guid)) {
        $skippedBuiltinOverlap++
        continue
    }
    if ($guid.Substring(4, 4) -eq '0000' -and $builtinNoCrc.Contains($guid)) {
        $skippedCrcCollision++
        continue
    }

    $supplementalLines.Add($trimmed)
}

if ($supplementalLines.Count -eq 0) {
    throw 'Parsed 0 supplemental Windows mappings from source file; refusing to write an empty database.'
}

$existingCount = 0
$addedGuids = 0
$removedGuids = 0
$modifiedGuids = 0
if (Test-Path -LiteralPath $TargetFile -PathType Leaf) {
    $oldMap = @{}
    foreach ($oldLine in ([IO.File]::ReadAllText($TargetFile, [Text.UTF8Encoding]::new($false)) -split "`r?`n")) {
        $t = $oldLine.Trim()
        if (-not $t -or $t.StartsWith('#')) { continue }
        $c = $t.IndexOf(',')
        if ($c -eq 32) {
            $oldMap[$t.Substring(0, 32).ToLowerInvariant()] = $t
        }
    }
    $existingCount = $oldMap.Count
    $newMap = @{}
    foreach ($nl in $supplementalLines) {
        $newMap[$nl.Substring(0, 32).ToLowerInvariant()] = $nl
    }
    foreach ($k in $newMap.Keys) {
        if (-not $oldMap.ContainsKey($k)) { $addedGuids++ }
        elseif ($oldMap[$k] -cne $newMap[$k]) { $modifiedGuids++ }
    }
    foreach ($k in $oldMap.Keys) {
        if (-not $newMap.ContainsKey($k)) { $removedGuids++ }
    }
}

Write-Host "Upstream Windows lines     : $windowsTotal"
Write-Host "Skipped non-32hex/generic  : $skippedNonGuid"
Write-Host "Skipped duplicate GUIDs    : $skippedDuplicate"
Write-Host "Skipped SDL3 built-in exact: $skippedBuiltinOverlap"
Write-Host "Skipped SDL3 built-in CRC0 : $skippedCrcCollision"
Write-Host "Net supplemental entries   : $($supplementalLines.Count)"
if ($existingCount -gt 0) {
    Write-Host "Delta vs existing target   : old=$existingCount -> new=$($supplementalLines.Count) (added=$addedGuids, modified=$modifiedGuids, removed=$removedGuids)"
} else {
    Write-Host "Delta vs existing target   : new file ($($supplementalLines.Count) entries)"
}

$header = @(
    "# QKeyMapper Bundled SDL_GameControllerDB Supplemental Mappings (Windows only)",
    "# Generated by scripts/update_sdl3_gamecontrollerdb.ps1",
    "# Policy: Supplement-only; excludes all GUIDs already present in SDL3's built-in database.",
    "# Upstream Repository : $SourceUrl",
    "# Upstream Commit     : $SourceCommit",
    "# Upstream Date       : $SourceDate",
    "# Upstream SHA-256    : $actualSha256",
    "# SDL3 Baseline       : $sdlVersion ($($builtinExact.Count) built-in Windows GUIDs excluded)",
    "# Supplemental Entries: $($supplementalLines.Count)",
    ""
)

$outputContent = ($header -join "`n") + ($supplementalLines -join "`n") + "`n"

if ($DryRun) {
    Write-Host "[DryRun] Target file would be written: $TargetFile ($($outputContent.Length) chars)"
    if ($LicenseFile) {
        Write-Host "[DryRun] Target license would be written: $TargetLicenseFile"
    }
    Write-Host "[DryRun] Validation PASSED. No files were modified."
    exit 0
}

Write-Utf8NoBomLf -Destination $TargetFile -Text $outputContent
$targetSha = (Get-FileHash -Algorithm SHA256 -LiteralPath $TargetFile).Hash.ToLowerInvariant()
Write-Host "Updated target file : $TargetFile (sha256=$targetSha)"

if ($LicenseFile) {
    $licText = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $LicenseFile).Path, [Text.UTF8Encoding]::new($false))
    if ($licText.Length -gt 0 -and $licText[0] -eq [char]0xFEFF) {
        $licText = $licText.Substring(1)
    }
    Write-Utf8NoBomLf -Destination $TargetLicenseFile -Text $licText
    $licOutSha = (Get-FileHash -Algorithm SHA256 -LiteralPath $TargetLicenseFile).Hash.ToLowerInvariant()
    Write-Host "Updated license file: $TargetLicenseFile (sha256=$licOutSha)"
}
