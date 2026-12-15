#requires -Version 7.2
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build_release.ps1')
$testRoot = Join-Path $PSScriptRoot '_test_work'
Reset-WorkDirectory $testRoot $PSScriptRoot
$script:CommandLogPath = Join-Path $testRoot 'native.log'
$passed = 0
function Check([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw "FAILED: $Message" }
    $script:passed++
    Write-Host "PASS: $Message"
}
function Expect-Failure([scriptblock]$Action, [string]$Pattern, [string]$Message) {
    $failure = $null
    try { & $Action | Out-Null } catch { $failure = $_.Exception.Message }
    Check ($null -ne $failure -and $failure -match $Pattern) "$Message (diagnostic=$failure)"
}
function Put([string]$Path, [string]$Content) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $Path) -Force | Out-Null
    [IO.File]::WriteAllText($Path, $Content, [Text.UTF8Encoding]::new($false))
}
function Git([string]$Repo, [string[]]$ArgsList) { Invoke-Git $Repo $ArgsList | Out-Null }

$encodingMessage = '未找到 PDB 文件，正在链接对象，如同没有调试信息一样'
$encoded = [IO.MemoryStream]::new([Text.Encoding]::GetEncoding(936).GetBytes($encodingMessage))
try { Check ((Convert-NativeOutput $encoded) -ceq $encodingMessage) 'CP936 compiler diagnostics decode without replacement characters' } finally { $encoded.Dispose() }
$encoded = [IO.MemoryStream]::new([Text.Encoding]::UTF8.GetBytes('UTF-8 中文文件名'))
try { Check ((Convert-NativeOutput $encoded) -ceq 'UTF-8 中文文件名') 'UTF-8 Git output remains intact' } finally { $encoded.Dispose() }

$seed = Join-Path $testRoot 'seed'
New-Item -ItemType Directory -Path $seed | Out-Null
Git $seed @('init', '-b', 'master')
Git $seed @('config', 'user.email', 'release-test@example.invalid')
Git $seed @('config', 'user.name', 'Release self-check')
Git $seed @('config', 'core.autocrlf', 'false')
Put (Join-Path $testRoot 'fixture-ignore') ''
Git $seed @('config', 'core.excludesfile', (Join-Path $testRoot 'fixture-ignore'))
Put "$seed/QKeyMapper/QKeyMapper.rc" 'VALUE "ProductVersion", "v1.5.0.20261016"'
Put "$seed/tracked.txt" 'initial'
foreach ($path in @('src/main.rs','Cargo.toml','Cargo.lock','rust-toolchain.toml')) {
    Put "$seed/mcp_bridge_rust/$path" "fixture-$path"
}
Git $seed @('add', '.')
Git $seed @('commit', '-m', 'fixture baseline')
$variants = @()
foreach ($name in @('Qt6_x64', 'Qt5_x64', 'Qt5_x86')) {
    $repo = Join-Path $testRoot $name
    Invoke-Native 'git.exe' @('clone', '--quiet', $seed, $repo) | Out-Null
    Git $repo @('config', 'user.email', 'release-test@example.invalid')
    Git $repo @('config', 'user.name', 'Release self-check')
    Git $repo @('config', 'core.autocrlf', 'false')
    Git $repo @('config', 'core.excludesfile', (Join-Path $testRoot 'fixture-ignore'))
    $variants += [pscustomobject]@{ Name = $name; Repository = $repo }
}
Expect-Failure { Assert-SynchronizedSources $variants } '缺少必需文件.*QKeyMapper使用手册.html' 'missing manual blocks synchronized sources before building'
Put "$seed/readme/QKeyMapper使用手册.html" '<!doctype html><title>发布手册</title>'
Git $seed @('add', 'readme/QKeyMapper使用手册.html')
Git $seed @('commit', '-m', 'add published manual')
foreach ($variant in $variants) { Git $variant.Repository @('pull', '--ff-only', 'origin', 'master') }
$source = Assert-SynchronizedSources $variants
Check (Test-Path -LiteralPath "$($variants[2].Repository)/readme/QKeyMapper使用手册.html") 'manual arrives through fast-forward pull in old checkout'
Check ($source.Version -ceq 'v1.5.0.20261016') 'clean synchronized sources'
$repo = $variants[0].Repository
Put "$repo/untracked.txt" 'untracked'
Expect-Failure { Assert-Repository $variants[0] } '未提交改动.*|untracked.txt' 'untracked file blocks release'
Remove-Item -LiteralPath "$repo/untracked.txt"
Put "$repo/tracked.txt" 'modified'
Expect-Failure { Assert-Repository $variants[0] } '未提交改动' 'unstaged change blocks release'
Git $repo @('add', 'tracked.txt')
Expect-Failure { Assert-Repository $variants[0] } '未提交改动' 'staged change blocks release'
Git $repo @('commit', '-m', 'local commit')
Expect-Failure { Assert-SynchronizedSources $variants } 'HEAD 不等于 origin/master' 'local ahead commit blocks release'

Put "$seed/tracked.txt" 'remote modification'
Git $seed @('add', '.')
Git $seed @('commit', '-m', 'remote commit')
Expect-Failure { Invoke-Git $repo @('pull', '--ff-only', 'origin', 'master') } '命令失败' 'diverged history rejects fast-forward pull'
Git $repo @('reset', '--hard', 'origin/master')
foreach ($variant in $variants | Select-Object -Skip 1) { Git $variant.Repository @('pull', '--ff-only', 'origin', 'master') }
$null = Assert-SynchronizedSources $variants
Git $repo @('switch', '-c', 'fixture-other-branch')
Expect-Failure { Assert-Repository $variants[0] } '必须位于 master' 'wrong branch blocks release'
Git $repo @('switch', 'master')
Put "$repo/QKeyMapper/QKeyMapper.rc" 'VALUE "ProductVersion", "v1.5.0.20260230"'
Expect-Failure { Get-SourceVersion $repo } '日期无效' 'invalid date rejected'
Put "$repo/QKeyMapper/QKeyMapper.rc" 'VALUE "ProductVersion", "v1.5.0.20261017"'
Check ((Get-SourceVersion $repo) -cne (Get-SourceVersion $seed)) 'version discrepancy detectable'
Git $repo @('restore', 'QKeyMapper/QKeyMapper.rc')
Expect-Failure { Invoke-Native $env:ComSpec @('/d', '/s', '/c', 'exit /b 7') } '退出码 7' 'native failure exit code preserved'
$warningVariant = [pscustomobject]@{ Name = 'Qt5_x64'; QtVersion = '5.15.2'; QtRoot = 'C:/Qt/Qt6/5.15.2/msvc2019_64'; BuildDirectory = Join-Path $testRoot 'warning-fixture' }
Put "$($warningVariant.BuildDirectory)/Makefile.Release" 'LIBS = C:\Qt\Qt6\5.15.2\msvc2019_64\lib\qtmain.lib'
$warningLog = Join-Path $testRoot 'warning.log'
Put $warningLog "qtmain.lib(qtmain_win.obj) : warning LNK4099: PDB 'qtmain.pdb' was not found; linking object as if no debug info"
Assert-BuildWarnings $warningLog $warningVariant
Check $true 'exact official Qt5 x64 vendor PDB exception accepted'
Put $warningLog "qtmain.lib(qtmain_win.obj) : warning LNK4099: $encodingMessage"
Assert-BuildWarnings $warningLog $warningVariant
Check $true 'localized official vendor PDB warning accepted'
$warningVariant.Name = 'Qt5_x86'
Expect-Failure { Assert-BuildWarnings $warningLog $warningVariant } '未获认可' 'variant and approved kit must match'
$warningVariant.QtRoot = 'C:/Qt/Qt6/5.15.2/msvc2019'
Put "$($warningVariant.BuildDirectory)/Makefile.Release" 'LIBS = C:\Qt\Qt6\5.15.2\msvc2019\lib\qtmain.lib'
Assert-BuildWarnings $warningLog $warningVariant
Check $true 'user-approved exact official Qt5 x86 vendor PDB exception accepted'
Put $warningLog "other.lib(other.obj) : warning LNK4099: $encodingMessage"
Expect-Failure { Assert-BuildWarnings $warningLog $warningVariant } '未获认可' 'unrelated library PDB warning still blocks release'
Put $warningLog 'source.cpp(12): warning C4100: unused parameter'
Expect-Failure { Assert-BuildWarnings $warningLog $warningVariant } '未获认可' 'project compiler warning blocks release'
Expect-Failure { Reset-WorkDirectory $testRoot $testRoot } '操作路径必须' 'cleanup refuses boundary root'
$linkTarget = Join-Path $testRoot 'junction-target'
New-Item -ItemType Directory -Path $linkTarget | Out-Null
$junction = Join-Path $testRoot 'junction'
New-Item -ItemType Junction -Path $junction -Target $linkTarget | Out-Null
Expect-Failure { Reset-WorkDirectory $junction $testRoot } '联接|链接' 'cleanup refuses junction'
Remove-Item -LiteralPath $junction

$baseline = Join-Path $testRoot 'baseline'
$work = Join-Path $testRoot 'work'
$release = Join-Path $testRoot 'release'
$stage = Join-Path $work 'staging/QKeyMapper_Qt6_x64'
$mcp = Join-Path $work 'verified-sidecar'
Put "$mcp/$script:McpBinary" 'verified Rust EXE fixture'
Put "$mcp/$script:McpLicense" 'combined project and dependency notices'
$verifiedLicense = Get-Item -LiteralPath "$mcp/$script:McpLicense"
Put "$mcp/README.md" 'Sidecar instructions'
Put "$mcp/QKeyMapper-LICENSE.txt" 'Sidecar license'
$inputs = @('src','Cargo.toml','Cargo.lock','rust-toolchain.toml')
$inputObjects = (Invoke-Git $seed (@('rev-parse') + @($inputs | ForEach-Object { "HEAD:mcp_bridge_rust/$_" }))).Output -split '\r?\n'
$sourceObjects = @{}
for ($i = 0; $i -lt $inputs.Count; $i++) { $sourceObjects[$inputs[$i]] = $inputObjects[$i] }
$mcpManifest = @{
    schema_version = 1; architecture = 'x86_64-pc-windows-msvc'; binary = 'qkeymapper_mcp.exe'
    app_local = @{}; rust_sources = $sourceObjects
    files = @(
        @{path = $script:McpBinary}
        @{path = $script:McpLicense; bytes = $verifiedLicense.Length; sha256 = (Get-FileHash -LiteralPath $verifiedLicense.FullName).Hash}
    )
}
Put "$mcp/bundle-manifest.json" ($mcpManifest | ConvertTo-Json -Depth 4)
$componentInput = Join-Path $testRoot 'component-input'
New-Item -ItemType Directory -Path $componentInput | Out-Null
$archive = Join-Path $componentInput 'QKeyMapperMcp-x64.zip'
$digestFile = Join-Path $componentInput 'QKeyMapperMcp-x64.sha256'
[IO.Compression.ZipFile]::CreateFromDirectory($mcp, $archive, [IO.Compression.CompressionLevel]::Optimal, $true)
Put $digestFile ('0' * 64)
Expect-Failure { Read-McpSidecarInput $componentInput $seed } 'SHA256.*不符' 'sidecar input rejects a mismatched ZIP digest'
Put $digestFile (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
Check ((Read-McpSidecarInput $componentInput $seed).Archive -eq $archive) 'sidecar input accepts the authorized ZIP, license and matching Rust sources'
$componentZip = [IO.Compression.ZipFile]::Open($archive, [IO.Compression.ZipArchiveMode]::Update)
try { $componentZip.GetEntry("verified-sidecar/$script:McpLicense").Delete() } finally { $componentZip.Dispose() }
Put $digestFile (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
Expect-Failure { Read-McpSidecarInput $componentInput $seed } '缺少有效的.*QKeyMapper-MCP-Licenses.txt' 'sidecar input rejects an archive without the combined license even when the archive digest matches'
Put "$baseline/mcp/runtime/python.exe" 'stale bundled Python'
Put "$baseline/mcp/bundle-manifest.json" 'stale component manifest'
Put "$baseline/mcp/README.md" 'stale component guide'
Put "$baseline/qkeymapper-mcp-rust.exe" 'stale root bridge'
Put "$baseline/$script:McpBinary" 'stale standalone bridge'
Put "$baseline/licenses/$script:McpLicense" 'stale combined license'
Put "$baseline/SDL2.dll" 'stale sdl2'
Put "$baseline/gamepad/stale_user.txt" 'stale gamepad runtime'
Put "$baseline/映射表模版/keep.ini" 'template'
Put "$baseline/keymapdata.ini" 'private runtime data'
Put "$baseline/sound.wav" 'runtime wav'
Put "$baseline/log/old.dmp" 'runtime crash'
Put "$baseline/utils/script/deleted.ahk" 'removed script'
Put "$baseline/utils/ahk.exe" 'maintained dependency'
Put "$baseline/old.pdb" 'symbols'
Put "$baseline/QKeyMapper使用手册.html" 'old manual'
Put "$baseline/QKeyMapper按键名称说明.pdf" 'old keys'
Put "$baseline/other.pdf" 'unrelated document'
$obsoleteDocuments = @('QKeyMapper使用说明.pdf', 'QKeyMapper映射键参数速查表.pdf', 'QKeyMapper正则匹配规则说明.pdf', '组合键支持按键列表.pdf')
foreach ($name in $obsoleteDocuments) { Put (Join-Path $baseline $name) 'obsolete document' }
Put "$release/QKeyMapper.exe" 'new main'
Put "$release/QKeyMapperCrashReporter.exe" 'new helper'
foreach ($variant in $variants) {
    $variantRepo = $variant.Repository
    $variantStage = Join-Path $work "staging/QKeyMapper_$($variant.Name)"
    $manualContent = "<!doctype html><title>$($variant.Name) 手册</title><p>current</p>"
    Put "$variantRepo/QKeyMapper/ahk_utils/script/current.ahk" 'new script'
    Put "$variantRepo/QKeyMapper/ahk_utils/readme.txt" 'readme'
    Put "$variantRepo/QKeyMapper_Keyname.pdf" "keys-$($variant.Name)"
    Put "$variantRepo/readme/QKeyMapper使用手册.html" $manualContent
    $architecture = if ($variant.Name -eq 'Qt5_x86') { 'x86' } else { 'x64' }
    foreach ($arch in @('x64','x86')) {
        Put "$variantRepo/QKeyMapper/IbInputSimulator/lib/$arch/IbInputSimulator.dll" "vendor-$arch"
        Put "$variantRepo/QKeyMapper/SDL3/lib/$arch/SDL3.dll" "sdl3-$arch"
    }
    Put "$variantRepo/QKeyMapper/SDL3/LICENSE.txt" "sdl3-license-$($variant.Name)"
    Put "$variantRepo/QKeyMapper/gamepad/user_gamecontrollerdb_template.txt" "# gamepad-template-$($variant.Name)`n"
    Put "$variantRepo/QKeyMapper/gamepad/SDL_GameControllerDB-LICENSE.txt" "gcdb-license-$($variant.Name)"
    foreach ($name in $script:IbInputLicenseFiles) { Put "$variantRepo/QKeyMapper/IbInputSimulator/licenses/$name" "license-$name" }
    if ($architecture -eq 'x64') {
        foreach ($name in $script:RazerDriverFiles) { Put "$variantRepo/QKeyMapper/RazerDriver/$name" "owned-$name" }
        Put "$variantRepo/QKeyMapper/RazerDriver/INTEGRATION_GUIDE.md" 'developer reference'
    }
    Put "$baseline/RazerDriver/INTEGRATION_GUIDE.md" 'stale developer reference'
    Put "$baseline/RazerDriver/manage_driver.bat" 'stale manager'
    Prepare-Package $baseline $variantStage $variantRepo $release $work $architecture $mcp
    Check (-not (Test-Path -LiteralPath "$variantStage/mcp")) "$($variant.Name) excludes the component directory, manifest and guide"
    Check (-not (Test-Path -LiteralPath "$variantStage/qkeymapper-mcp-rust.exe")) "$($variant.Name) excludes the stale root bridge"
    if ($architecture -eq 'x64') {
        Check ((Get-FileHash -LiteralPath "$variantStage/$script:McpBinary").Hash -eq
               (Get-FileHash -LiteralPath "$mcp/$script:McpBinary").Hash) "$($variant.Name) gets the verified sibling Rust binary"
        Check ((Get-FileHash -LiteralPath "$variantStage/licenses/$script:McpLicense").Hash -eq
               (Get-FileHash -LiteralPath $verifiedLicense.FullName).Hash) "$($variant.Name) gets the verified combined notice"
        Check (-not (Test-Path -LiteralPath "$variantStage/bundle-manifest.json")) "$($variant.Name) excludes the component manifest at the root"
        Check (-not (Test-Path -LiteralPath "$variantStage/README.md")) "$($variant.Name) excludes the component guide at the root"
    } else {
        Check (-not (Test-Path -LiteralPath "$variantStage/$script:McpBinary")) 'Qt5 x86 excludes the standalone bridge'
        Check (-not (Test-Path -LiteralPath "$variantStage/licenses/$script:McpLicense")) 'Qt5 x86 excludes stale MCP licenses'
    }
    Check ([IO.File]::ReadAllText("$variantStage/IbInputSimulator.dll") -ceq "vendor-$architecture") "$($variant.Name) deploys matching IbInput DLL"
    Check (Test-Path -LiteralPath "$variantStage/licenses/IbInputSimulator/IbInputSimulator-LICENSE.txt") "$($variant.Name) includes IbInput license"
    Check ([IO.File]::ReadAllText("$variantStage/SDL3.dll") -ceq "sdl3-$architecture") "$($variant.Name) deploys matching SDL3 DLL"
    Check (-not (Test-Path -LiteralPath "$variantStage/SDL2.dll")) "$($variant.Name) removes stale baseline SDL2.dll"
    Check ([IO.File]::ReadAllText("$variantStage/licenses/SDL3/LICENSE.txt") -ceq "sdl3-license-$($variant.Name)") "$($variant.Name) includes SDL3 license"
    Check ([IO.File]::ReadAllText("$variantStage/licenses/SDL_GameControllerDB/LICENSE.txt") -ceq "gcdb-license-$($variant.Name)") "$($variant.Name) includes SDL_GameControllerDB license"
    Check ([IO.File]::ReadAllText("$variantStage/gamepad/gamecontrollerdb.txt") -ceq "# gamepad-template-$($variant.Name)`n") "$($variant.Name) deploys gamepad user template"
    Check (-not (Test-Path -LiteralPath "$variantStage/gamepad/stale_user.txt")) "$($variant.Name) resets stale baseline gamepad directory"
    if ($architecture -eq 'x64') {
        Check ([IO.File]::ReadAllText("$variantStage/RazerDriver/manage_driver.bat") -ceq 'owned-manage_driver.bat') "$($variant.Name) includes manual driver manager"
    } else {
        Check (-not (Test-Path -LiteralPath "$variantStage/RazerDriver")) 'Qt5_x86 excludes the entire driver directory, including stale baseline content'
    }
    Check (-not (Test-Path -LiteralPath "$variantStage/RazerDriver/INTEGRATION_GUIDE.md")) "$($variant.Name) excludes developer reference from source and stale baseline"
    Check ([IO.File]::ReadAllText("$variantStage/QKeyMapper使用手册.html") -ceq $manualContent) "$($variant.Name) deploys current manual from its own repository"
    Check ([IO.File]::ReadAllText("$variantStage/QKeyMapper按键名称说明.pdf") -ceq "keys-$($variant.Name)") "$($variant.Name) keeps and refreshes keyname PDF"
    foreach ($name in $obsoleteDocuments) { Check (-not (Test-Path -LiteralPath (Join-Path $variantStage $name))) "$($variant.Name) excludes $name" }
    Check (Test-Path -LiteralPath "$variantStage/other.pdf") "$($variant.Name) preserves unrelated PDF"
    $variantZip = Join-Path $work "QKeyMapper_v1.5.0.20261016_$($variant.Name).zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($variantStage, $variantZip, [IO.Compression.CompressionLevel]::Optimal, $true)
    Assert-PackageZip $variantZip $variantStage
    $archive = [IO.Compression.ZipFile]::OpenRead($variantZip)
    try {
        $entry = $archive.GetEntry("QKeyMapper_$($variant.Name)/QKeyMapper使用手册.html")
        Check ($null -ne $entry) "$($variant.Name) ZIP contains manual under expected root"
        $reader = [IO.StreamReader]::new($entry.Open(), [Text.Encoding]::UTF8)
        try { Check ($reader.ReadToEnd() -ceq $manualContent) "$($variant.Name) ZIP manual matches its repository" } finally { $reader.Dispose() }
        Check ($null -ne $archive.GetEntry("QKeyMapper_$($variant.Name)/QKeyMapper按键名称说明.pdf")) "$($variant.Name) ZIP retains keyname PDF"
        Check ($null -ne $archive.GetEntry("QKeyMapper_$($variant.Name)/SDL3.dll")) "$($variant.Name) ZIP contains SDL3.dll"
        Check ($null -eq $archive.GetEntry("QKeyMapper_$($variant.Name)/SDL2.dll")) "$($variant.Name) ZIP excludes stale SDL2.dll"
        Check ($null -ne $archive.GetEntry("QKeyMapper_$($variant.Name)/licenses/SDL3/LICENSE.txt")) "$($variant.Name) ZIP contains SDL3 license"
        Check ($null -ne $archive.GetEntry("QKeyMapper_$($variant.Name)/licenses/SDL_GameControllerDB/LICENSE.txt")) "$($variant.Name) ZIP contains SDL_GameControllerDB license"
        Check ($null -ne $archive.GetEntry("QKeyMapper_$($variant.Name)/gamepad/gamecontrollerdb.txt")) "$($variant.Name) ZIP contains gamepad user template"
        if ($architecture -eq 'x86') {
            Check (@($archive.Entries | Where-Object { $_.FullName -like '*/RazerDriver/*' }).Count -eq 0) 'Qt5_x86 ZIP contains no Razer driver payload'
        }
        foreach ($name in $obsoleteDocuments) { Check ($null -eq $archive.GetEntry("QKeyMapper_$($variant.Name)/$name")) "$($variant.Name) ZIP excludes $name" }
    } finally { $archive.Dispose() }
    if ($architecture -eq 'x86') {
        $archive = [IO.Compression.ZipFile]::Open($variantZip, [IO.Compression.ZipArchiveMode]::Update)
        try { $null = $archive.CreateEntry("QKeyMapper_$($variant.Name)/$script:McpBinary") } finally { $archive.Dispose() }
        Expect-Failure { Assert-PackageZip $variantZip $variantStage } '不适用的 MCP' 'Qt5 x86 ZIP rejects a misplaced standalone bridge'
    }
}
$driverSource = "$repo/QKeyMapper/RazerDriver/x64/RzDev_0306.sys"
$driverSaved = [IO.File]::ReadAllText($driverSource)
Remove-Item -LiteralPath $driverSource
Expect-Failure { Prepare-Package $baseline $stage $repo $release $work } '缺少必需文件.*RzDev_0306.sys' 'missing driver payload blocks staging before reset'
Check ([IO.File]::ReadAllText("$stage/RazerDriver/manage_driver.bat") -ceq 'owned-manage_driver.bat') 'missing driver source preserves existing stage'
Put $driverSource $driverSaved
Check ([IO.File]::ReadAllText("$baseline/QKeyMapper使用手册.html") -ceq 'old manual') 'baseline manual is not overwritten'
foreach ($name in $obsoleteDocuments) { Check (Test-Path -LiteralPath (Join-Path $baseline $name)) "baseline $name is not deleted" }
$originalManual = [IO.File]::ReadAllText("$repo/readme/QKeyMapper使用手册.html")
Remove-Item -LiteralPath "$repo/readme/QKeyMapper使用手册.html"
Expect-Failure { Prepare-Package $baseline $stage $repo $release $work } '缺少必需文件.*QKeyMapper使用手册.html' 'missing manual stops deployment'
Check ([IO.File]::ReadAllText("$stage/QKeyMapper使用手册.html") -ceq $originalManual) 'missing source manual does not reset existing stage'
Put "$repo/readme/QKeyMapper使用手册.html" $originalManual
$sdlSource = "$repo/QKeyMapper/SDL3/lib/x64/SDL3.dll"
$sdlSaved = [IO.File]::ReadAllText($sdlSource)
Remove-Item -LiteralPath $sdlSource
Expect-Failure { Prepare-Package $baseline $stage $repo $release $work 'x64' $mcp } '缺少必需文件.*SDL3\.dll' 'missing SDL3.dll blocks staging before reset'
Check ([IO.File]::ReadAllText("$stage/SDL3.dll") -ceq 'sdl3-x64') 'missing SDL3.dll preserves existing stage'
Put $sdlSource $sdlSaved
$templateSource = "$repo/QKeyMapper/gamepad/user_gamecontrollerdb_template.txt"
$templateSaved = [IO.File]::ReadAllText($templateSource)
Remove-Item -LiteralPath $templateSource
Expect-Failure { Prepare-Package $baseline $stage $repo $release $work 'x64' $mcp } '缺少必需文件.*user_gamecontrollerdb_template\.txt' 'missing gamepad template blocks staging before reset'
Check ([IO.File]::ReadAllText("$stage/gamepad/gamecontrollerdb.txt") -ceq $templateSaved) 'missing gamepad template preserves existing stage'
Put $templateSource $templateSaved
Check (Test-Path -LiteralPath "$baseline/SDL2.dll") 'baseline SDL2.dll is not deleted'
Check (Test-Path -LiteralPath "$baseline/gamepad/stale_user.txt") 'baseline gamepad folder is not deleted'
Check (Test-Path -LiteralPath "$stage/映射表模版/keep.ini") 'mapping template preserved'
Check (-not (Test-Path -LiteralPath "$stage/keymapdata.ini")) 'runtime INI removed'
Check (-not (Test-Path -LiteralPath "$stage/sound.wav")) 'runtime WAV removed'
Check (-not (Test-Path -LiteralPath "$stage/log")) 'crash logs removed'
Check (-not (Test-Path -LiteralPath "$stage/utils/script/deleted.ahk")) 'deleted script not retained'
Check ((Get-Content -LiteralPath "$stage/utils/script/current.ahk") -ceq 'new script') 'source scripts deployed'
Check (Test-Path -LiteralPath "$baseline/keymapdata.ini") 'maintained baseline untouched'
Check (-not (Test-Path -LiteralPath "$stage/old.pdb")) 'PDB excluded'
$zip = Join-Path $work 'QKeyMapper_v1.5.0.20261016_Qt6_x64.zip'
Assert-PackageZip $zip $stage
Check $true 'ZIP root, contents, EXE, manual and MCP file hashes and updater name checked'
foreach ($relative in @($script:McpBinary, "licenses/$script:McpLicense", 'SDL3.dll', 'licenses/SDL3/LICENSE.txt', 'licenses/SDL_GameControllerDB/LICENSE.txt', 'gamepad/gamecontrollerdb.txt')) {
    $file = Join-Path $stage $relative
    $original = [IO.File]::ReadAllText($file)
    Put $file ('!' * $original.Length)
    Expect-Failure { Assert-PackageZip $zip $stage } ('不一致.*' + [regex]::Escape($relative)) "same-length stale ZIP member $relative rejected by hash"
    Put $file $original
}
foreach ($relative in @('SDL3.dll', 'licenses/SDL3/LICENSE.txt', 'licenses/SDL_GameControllerDB/LICENSE.txt', 'gamepad/gamecontrollerdb.txt')) {
    $stagedPath = Join-Path $stage $relative
    $savedContent = [IO.File]::ReadAllText($stagedPath)
    Remove-Item -LiteralPath $stagedPath
    Expect-Failure { Assert-PackageZip $zip $stage } ('缺少必需文件.*' + [regex]::Escape((Split-Path -Leaf $relative))) "ZIP check requires $relative in stage"
    Put $stagedPath $savedContent
}
$stagedLicense = Join-Path $stage "licenses/$script:McpLicense"
$originalLicense = [IO.File]::ReadAllText($stagedLicense)
Remove-Item -LiteralPath $stagedLicense
Expect-Failure { Assert-PackageZip $zip $stage } '缺少必需文件.*QKeyMapper-MCP-Licenses.txt' 'x64 ZIP requires the combined license in stage'
Put $stagedLicense $originalLicense
Expect-Failure { Assert-PackageZip "$work/invalid.zip" $stage } '文件名不符合' 'invalid updater filename rejected'
Put "$stage/QKeyMapper使用手册.html" ($originalManual.Replace('current', 'changed'))
Expect-Failure { Assert-PackageZip $zip $stage } '不一致.*QKeyMapper使用手册.html' 'same-length stale ZIP manual rejected by hash'
Put "$stage/QKeyMapper使用手册.html" $originalManual
Remove-Item -LiteralPath "$stage/QKeyMapper使用手册.html"
Expect-Failure { Assert-PackageZip $zip $stage } '缺少必需文件.*QKeyMapper使用手册.html' 'ZIP check requires manual in stage'
Put "$stage/QKeyMapper使用手册.html" $originalManual
Put "$stage/QKeyMapper.exe" 'bad main'
Expect-Failure { Assert-PackageZip $zip $stage } '不一致' 'same-length stale ZIP EXE rejected by hash'

$packageRoot = Join-Path $testRoot 'publish-fixture'
$publishWork = Join-Path $packageRoot '_work'
$pending = Join-Path $publishWork 'pending'
$oldVersion = 'v1.3.8.20260926'
$newVersion = 'v1.5.0.20261016'
foreach ($variant in $variants) {
    Put "$packageRoot/latest_release/QKeyMapper_${oldVersion}_$($variant.Name).zip" "old-$($variant.Name)"
    Put "$pending/QKeyMapper_${newVersion}_$($variant.Name).zip" "new-$($variant.Name)"
    foreach ($name in $script:SymbolNames) {
        Put "$packageRoot/$($variant.Name)_dump_analyze/$name" 'old symbol'
        Put "$pending/$($variant.Name)_dump_analyze/$name" 'new symbol'
    }
}
Put "$packageRoot/latest_release/diagnostic/keep.txt" 'preserve diagnostic'
Put "$packageRoot/latest_release/other.zip" 'unrelated zip'
Put "$packageRoot/Qt6_x64_dump_analyze/windbg.txt" 'preserve tool'
$lockedSource = "$pending/QKeyMapper_${newVersion}_Qt5_x64.zip"
$lock = [IO.File]::Open($lockedSource, [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
try { Expect-Failure { Publish-Release $packageRoot $pending $publishWork $variants $newVersion } '已恢复上一套' 'publish failure triggers rollback after partial replacement' }
finally { $lock.Dispose() }
foreach ($variant in $variants) {
    Check ((Get-Content -LiteralPath "$packageRoot/latest_release/QKeyMapper_${oldVersion}_$($variant.Name).zip") -ceq "old-$($variant.Name)") "rollback restores $($variant.Name) ZIP"
    Check (-not (Test-Path -LiteralPath "$packageRoot/latest_release/QKeyMapper_${newVersion}_$($variant.Name).zip")) "rollback removes $($variant.Name) new ZIP"
    Check ((Get-Content -LiteralPath "$packageRoot/$($variant.Name)_dump_analyze/QKeyMapper.exe") -ceq 'old symbol') "rollback restores $($variant.Name) symbols"
}
Publish-Release $packageRoot $pending $publishWork $variants $newVersion
Check (@(Get-ChildItem -LiteralPath "$packageRoot/latest_release" -File | Where-Object { $_.Name -cmatch $script:AssetPattern }).Count -eq 3) 'exactly three formal ZIPs published'
Check (Test-Path -LiteralPath "$packageRoot/latest_release/diagnostic/keep.txt") 'diagnostic folder preserved'
Check (Test-Path -LiteralPath "$packageRoot/latest_release/other.zip") 'unrelated ZIP preserved'
Check ((Get-Content -LiteralPath "$packageRoot/Qt6_x64_dump_analyze/QKeyMapperCrashReporter.pdb") -ceq 'new symbol') 'helper symbols published'
Check (Test-Path -LiteralPath "$packageRoot/Qt6_x64_dump_analyze/windbg.txt") 'analysis tool preserved'
Check (Test-Path -LiteralPath "$publishWork/previous_release/latest_release/QKeyMapper_${oldVersion}_Qt6_x64.zip") 'previous release backup retained'
Publish-Release $packageRoot $pending $publishWork $variants $newVersion
Check (@(Get-ChildItem -LiteralPath "$publishWork/previous_release/latest_release" -File).Count -eq 3) 'repeat publication keeps exactly one backup generation'
Check (-not (Test-Path -LiteralPath "$publishWork/previous_release/latest_release/QKeyMapper_${oldVersion}_Qt6_x64.zip")) 'older backup generation does not accumulate'

foreach ($case in @('success', 'missing-script', 'parse-error', 'native-failure', 'missing-powershell')) {
    $folder = Join-Path $testRoot "launcher-$case"
    New-Item -ItemType Directory -Path $folder -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'build_release.bat') -Destination $folder
    switch ($case) {
        'success' { Put "$folder/build_release.ps1" 'Write-Host "fixture success"; exit 0' }
        'parse-error' { Put "$folder/build_release.ps1" 'if (' }
        'native-failure' { Put "$folder/build_release.ps1" 'Write-Host "fixture native failure"; exit 7' }
        'missing-powershell' { Put "$folder/build_release.ps1" 'exit 0' }
    }
}
$dirtyLauncher = Join-Path $testRoot 'launcher-dirty-repository'
New-Item -ItemType Directory -Path $dirtyLauncher -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'build_release.bat') -Destination $dirtyLauncher
$fixtureScript = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'build_release.ps1'))
$realRepositories = @('F:/work/code/mygit_hub/QKeyMapper', 'F:/work/code/mygit_hub/QKeyMapper_Qt5', 'F:/work/code/mygit_hub/QKeyMapper_Qt5_32bit/QKeyMapper_Qt5_x86')
for ($index = 0; $index -lt 3; $index++) {
    $fixtureScript = $fixtureScript.Replace("Repository = '$($realRepositories[$index])'", "Repository = '$($variants[$index].Repository)'")
}
Put (Join-Path $dirtyLauncher 'build_release.ps1') $fixtureScript

# Start-Process reproduces traditional CMD's skipped UTF-8 command bug; a ConPTY alone does not.
$enterFile = Join-Path $testRoot 'enter.txt'
Put $enterFile "`r`n"
$launcherCases = @(
    @{ Name = 'success'; Exit = 0; Message = 'fixture success' }
    @{ Name = 'native-failure'; Exit = 7; Message = '退出码 7' }
    @{ Name = 'parse-error'; Exit = 1; Message = '退出码 1' }
    @{ Name = 'missing-script'; Exit = 1; Message = '缺少脚本' }
    @{ Name = 'missing-powershell'; Exit = 1; Message = '找不到 PowerShell' }
    @{ Name = 'dirty-repository'; Exit = 1; Message = '未提交改动' }
)
foreach ($case in $launcherCases) {
    $folder = Join-Path $testRoot "launcher-$($case.Name)"
    $stdout = Join-Path $folder 'stdout.txt'
    $stderr = Join-Path $folder 'stderr.txt'
    $command = '"{0}\build_release.bat"' -f $folder
    $process = $null
    try {
        if ($case.Name -eq 'missing-powershell') {
            $command = 'set "ProgramFiles={0}" & set "PATH={1}\System32" & call "{2}\build_release.bat"' -f (Join-Path $testRoot 'no-program-files'), $env:SystemRoot, $folder
        }
        $process = Start-Process -FilePath $env:ComSpec -ArgumentList @('/d', '/c', $command) -WindowStyle Hidden -RedirectStandardInput $enterFile -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru
        if (-not $process.WaitForExit(15000)) { throw "Launcher timed out: $($case.Name)" }
        $output = [IO.File]::ReadAllText($stdout)
        $errors = [IO.File]::ReadAllText($stderr)
        Check ($process.ExitCode -eq $case.Exit) "traditional CMD $($case.Name) preserves exit $($case.Exit)"
        Check ($output.Contains($case.Message) -and $output.Contains('按任意键关闭窗口')) "traditional CMD $($case.Name) displays reason and closing prompt"
        Check (($case.Name -eq 'parse-error' -and $errors -match 'ParserError' -and $errors -notmatch 'is not recognized|不是内部或外部命令') -or ($case.Name -ne 'parse-error' -and $errors.Length -eq 0)) "traditional CMD $($case.Name) has no unexpected command error"
    } finally {
        if ($process) {
            if (-not $process.HasExited) { $process.Kill($true); $process.WaitForExit() }
            $process.Dispose()
        }
    }
}

# Keep stdin open to prove that the unmodified BAT waits, then supply its closing key.
foreach ($case in $launcherCases) {
    $folder = Join-Path $testRoot "launcher-$($case.Name)"
    $info = [Diagnostics.ProcessStartInfo]::new($env:ComSpec, ('/d /c ""{0}\build_release.bat""' -f $folder))
    if ($case.Name -eq 'missing-powershell') {
        $info.Arguments = '/d /c set "ProgramFiles={0}" & set "PATH={1}\System32" & call "{2}\build_release.bat"' -f (Join-Path $testRoot 'no-program-files'), $env:SystemRoot, $folder
    }
    $info.UseShellExecute = $false
    $info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    $info.RedirectStandardInput = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.StandardOutputEncoding = [Text.Encoding]::UTF8
    $process = [Diagnostics.Process]::Start($info)
    try {
        $errors = $process.StandardError.ReadToEndAsync()
        $line = $process.StandardOutput.ReadLineAsync()
        $deadline = [DateTime]::UtcNow.AddSeconds(15)
        $promptSeen = $false
        while ([DateTime]::UtcNow -lt $deadline) {
            if (-not $line.Wait(100)) { continue }
            if ($null -eq $line.Result) { break }
            if ($line.Result.Contains('按任意键关闭窗口')) { $promptSeen = $true; break }
            $line = $process.StandardOutput.ReadLineAsync()
        }
        Check ($promptSeen -and -not $process.WaitForExit(300)) "$($case.Name) waits for input after showing result"
        $process.StandardInput.WriteLine()
        if (-not $process.WaitForExit(10000)) { throw "Launcher did not exit after input: $($case.Name)" }
        Check ($process.ExitCode -eq $case.Exit) "$($case.Name) preserves exit after closing input"
    } finally {
        if (-not $process.HasExited) { $process.Kill($true); $process.WaitForExit() }
        $process.Dispose()
    }
}
Write-Host "`n$passed checks passed. Launcher fixtures: $testRoot"
