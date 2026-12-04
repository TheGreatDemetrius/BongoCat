# Verifies the Release executable that actually ships. installer/package.ps1 calls
# this, so packaging cannot swap the checked binary for one built without the
# hardening flags or without the uiAccess manifest.
param(
  [string]$Exe = 'x64\Release\BongoCat.exe'
)

$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot -Parent
if (-not [System.IO.Path]::IsPathRooted($Exe)) {
  $Exe = Join-Path $root $Exe
}
if (-not (Test-Path -LiteralPath $Exe)) {
  throw "Executable not found: $Exe"
}

# Newest SDK version first: sorting names would pick 10.0.9 over 10.0.26100.
function Find-SdkTool([string]$Name) {
  $bin = "${env:ProgramFiles(x86)}\Windows Kits\10\bin"
  $versions = Get-ChildItem -LiteralPath $bin -Directory -ErrorAction SilentlyContinue |
      Where-Object { $_.Name -as [version] } |
      Sort-Object { [version]$_.Name } -Descending
  foreach ($version in $versions) {
    $tool = Join-Path $version.FullName "x64\$Name"
    if (Test-Path -LiteralPath $tool) { return $tool }
  }
  return $null
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $vswhere)) {
  throw 'vswhere.exe not found. Install Visual Studio.'
}
$dumpbin = & $vswhere -latest -products * -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\dumpbin.exe' |
    Select-Object -First 1
if (-not $dumpbin) {
  throw 'dumpbin.exe not found. Install the C++ build tools.'
}

# The project flags only ask for the hardening; dumpbin proves the linker
# recorded it in the PE the installer will sign and copy into Program Files.
$headers = & $dumpbin /headers $Exe | Out-String
$loadconfig = & $dumpbin /loadconfig $Exe | Out-String
if ($headers -notmatch 'Control Flow Guard') {
  throw 'Guard CF bit missing from the Release executable'
}
if ($headers -notmatch 'CET compatible') {
  throw 'CET compatible bit missing from the Release executable'
}
if ($loadconfig -notmatch '(?m)^\s*[1-9A-F][0-9A-F]*\s+Guard CF function count') {
  throw 'Guard CF function table is empty'
}

# GenerateManifest is off, so uiAccess="true" comes only from res\Release.manifest.
# Always-on-Top comes from WS_EX_TOPMOST; the uiAccess runtime benefit is unverified.
$mt = Find-SdkTool 'mt.exe'
if (-not $mt) {
  throw 'mt.exe not found. Install the Windows SDK.'
}
$manifest = Join-Path ([System.IO.Path]::GetTempPath()) "BongoCat-$([guid]::NewGuid().ToString('N')).manifest"
try {
  # The single quotes keep PowerShell from reading "#1" as a comment.
  & $mt '-nologo' "-inputresource:$Exe;#1" "-out:$manifest" | Out-Null
  if ($LASTEXITCODE -ne 0) {
    throw 'mt.exe could not extract the embedded manifest'
  }
  if (-not (Select-String -LiteralPath $manifest -SimpleMatch 'uiAccess="true"')) {
    throw 'uiAccess="true" is missing from the embedded manifest'
  }
}
finally {
  Remove-Item -LiteralPath $manifest -Force -ErrorAction SilentlyContinue
}

Write-Host "Verified $Exe (Guard CF, CET, Guard CF table, uiAccess manifest)."
