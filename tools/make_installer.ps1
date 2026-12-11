<#
    Build the Windows installer, from the binaries you actually just built.

        powershell -ExecutionPolicy Bypass -File tools\make_installer.ps1

    WHY THIS EXISTS. KobraSlicer.iss takes its VERSION from itself and its
    FILES from build\install_staging. Nothing populates that directory, so it
    goes stale silently -- and a stale staging directory produces an installer
    that is correctly named for the new version and filled with the old build.
    That shipped once: an installer labelled 1.2.1 that installed 1.2.0, with
    the release's headline feature missing and two fixed bugs back again.
    Every symptom pointed at the compiler and none of it was the compiler.

    So this script syncs first and verifies second, and refuses to package a
    staging tree older than the build it is supposed to contain.
#>
$ErrorActionPreference = 'Stop'
$root    = Split-Path -Parent $PSScriptRoot
$built   = Join-Path $root 'build\src\Release'
$staging = Join-Path $root 'build\install_staging'
$iscc    = 'C:\Program Files\Inno Setup 7\ISCC.exe'

foreach ($p in @($built, $staging, $iscc)) {
    if (-not (Test-Path $p)) { throw "Not found: $p" }
}

# RESOURCES TOO, NOT JUST BINARIES. The first version of this script synced
# three DLLs and called it done, which let a 1.2.2 installer go out carrying
# profiles dated 15 September -- including enable_prime_tower=1 on the C5,
# the very thing that release was fixing. The binaries were new, the version
# strings agreed, every check passed, and the shipped behaviour was the old
# behaviour. Resources are where the profiles live, so they are part of the
# build whether CMake treats them that way or not.
#
# /MIR so deletions propagate: a profile removed from the repo has to leave
# the installer too, or it keeps being shipped forever.
$resSrc = Join-Path $root 'resources'
$resDst = Join-Path $staging 'resources'
Write-Host "syncing resources ..."
& robocopy $resSrc $resDst /MIR /NFL /NDL /NJH /NJS /NP /R:2 /W:1 | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy failed with $LASTEXITCODE" }
Write-Host ("resources synced  ({0} files)" -f (Get-ChildItem $resDst -Recurse -File).Count)

# Only the project's own outputs; third-party DLLs in staging are not rebuilt.
$names = @('KobraSlicer.dll', 'kobra-slicer.exe', 'OrcaSlicer_profile_validator.exe')
foreach ($n in $names) {
    $src = Join-Path $built $n
    if (-not (Test-Path $src)) { continue }
    Copy-Item $src (Join-Path $staging $n) -Force
    Write-Host ("synced  {0}  {1:dd/MM HH:mm}" -f $n, (Get-Item $src).LastWriteTime)
}

# Verify rather than trust. If staging is still behind the build, something
# above silently did not apply, and packaging now would repeat the fault.
foreach ($n in $names) {
    $src = Join-Path $built $n
    $dst = Join-Path $staging $n
    if (-not (Test-Path $src)) { continue }
    $a = (Get-Item $src).LastWriteTime
    $b = (Get-Item $dst).LastWriteTime
    if ($b -lt $a) { throw "$n in staging ($b) is older than the build ($a). Refusing to package." }
}

# The version is defined in two places by hand and they must agree, or the
# installer's filename and the app's About box disagree -- which is exactly
# how the stale build went unnoticed for an hour.
$incVer = (Select-String -Path (Join-Path $root 'version.inc') -Pattern 'KOBRA_SLICER_VERSION "([^"]+)"').Matches[0].Groups[1].Value
$issVer = (Select-String -Path (Join-Path $root 'KobraSlicer.iss') -Pattern 'MyAppVersion "([^"]+)"').Matches[0].Groups[1].Value
if ($incVer -ne $issVer) { throw "version.inc says $incVer but KobraSlicer.iss says $issVer. Bump both." }
Write-Host "version $incVer agrees in version.inc and KobraSlicer.iss"

# Verify a resource actually crossed, rather than trusting robocopy's exit
# code. Pick a file that changes: if the staged copy differs from the repo
# copy, the sync did not do what it claimed and the installer would ship
# stale profiles again.
Get-ChildItem $resSrc -Recurse -File | ForEach-Object {
    $rel = $_.FullName.Substring($resSrc.Length + 1)
    $dst = Join-Path $resDst $rel
    if (-not (Test-Path $dst)) { throw "resource missing from staging: $rel" }
    if ((Get-Item $dst).Length -ne $_.Length) { throw "resource differs in staging: $rel" }
}
Write-Host "every resource present in staging at the same size"

# NEVER OVERWRITE A BUILD. ISCC writes to a filename built from the version
# alone, so a second build of the same version silently replaces the first.
# That is how the released 1.2.2 installer was lost: a rebuild on the same
# version number landed on top of the binary that had actually shipped, and
# there was no copy of it left anywhere. A failed build, a reverted build and
# the one that went out all have the same name and only the last one survives.
# So move any existing file aside, stamped with its own build time, before
# packaging. The current build keeps the clean name; every earlier one is kept.
$outDir  = Join-Path $root 'build\installer_output'
$outFile = Join-Path $outDir ("KobraSlicer_Windows_Installer_V{0}.exe" -f $incVer)
if (Test-Path $outFile) {
    $archive = Join-Path $outDir 'superseded'
    if (-not (Test-Path $archive)) { New-Item -ItemType Directory -Path $archive | Out-Null }
    $stamp = (Get-Item $outFile).LastWriteTime.ToString('yyyyMMdd-HHmmss')
    $kept  = Join-Path $archive ("KobraSlicer_Windows_Installer_V{0}_{1}.exe" -f $incVer, $stamp)
    Move-Item $outFile $kept
    Write-Host "kept the previous V$incVer build as superseded\$(Split-Path $kept -Leaf)"
}

& $iscc (Join-Path $root 'KobraSlicer.iss')
if ($LASTEXITCODE -ne 0) { throw "ISCC failed with $LASTEXITCODE" }
Write-Host "installer built from binaries dated $(((Get-Item (Join-Path $built 'KobraSlicer.dll')).LastWriteTime))"
