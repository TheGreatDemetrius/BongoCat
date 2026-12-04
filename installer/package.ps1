$ErrorActionPreference = 'Stop'
$RequiredNsisVersion = '3.13'
$Nsis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe"

Set-Location (Split-Path $PSScriptRoot -Parent)

if (-not (Test-Path -LiteralPath $Nsis)) {
  throw "makensis.exe not found. Install NSIS $RequiredNsisVersion."
}
$nsisVersion = ((& $Nsis /VERSION) -join ' ').Trim().TrimStart('v')
if ($nsisVersion -ne $RequiredNsisVersion) {
  throw "NSIS $RequiredNsisVersion is required, found '$nsisVersion'."
}

$msbuild = (Get-Command msbuild -ErrorAction SilentlyContinue).Source
if (-not $msbuild) {
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (-not (Test-Path $vswhere)) { throw 'MSBuild not found. Install Visual Studio 2026.' }
  $msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' |
      Select-Object -First 1
  if (-not $msbuild) { throw 'MSBuild not found. Install Visual Studio 2026.' }
}

& $msbuild BongoCat.slnx /p:Configuration=Release /p:Platform=x64
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# The packaged executable is this exact build output, so the hardening and
# uiAccess checks run before packaging: a local package must not skip them.
& (Join-Path $PSScriptRoot 'verify-release.ps1')

$hash = (Get-FileHash x64\Release\BongoCat.exe -Algorithm SHA256).Hash
# The installer refuses to compile without both hashes: the executable one goes
# to sign.ps1, the script one is checked by the installer before it runs the
# script elevated.
$signScriptHash = (Get-FileHash installer\sign.ps1 -Algorithm SHA256).Hash
& $Nsis `
    "/DAPP_SHA256=$hash" `
    "/DSIGN_SCRIPT_SHA256=$signScriptHash" `
    /INPUTCHARSET UTF8 installer\BongoCat.nsi
exit $LASTEXITCODE
