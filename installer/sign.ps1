param(
  [string]$Exe,
  [string]$ExpectedSha256,
  [string]$ThumbprintFile,
  [switch]$Commit,
  [switch]$Cleanup,
  [switch]$KeepInstalled
)

# The elevated installer inherits PSModulePath from the unelevated user, where
# %USERPROFILE%\Documents\WindowsPowerShell\Modules comes first. A medium-
# integrity process could plant a PKI module there and run code inside this
# elevated script without touching the protected staging directory. -File does
# not autoload modules before the script runs, so resetting the path before the
# first command is enough. Only the machine path remains, which is admin-only.
$env:PSModulePath = [Environment]::GetEnvironmentVariable('PSModulePath', 'Machine')
if (-not $env:PSModulePath) {
  $env:PSModulePath = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\Modules'
}

$ErrorActionPreference = 'Stop'

$BongoCatSubject = 'CN=BongoCat Local Signing'
$AppKey = 'HKLM:\Software\BongoCat'

# The thumbprint of the installed copy comes from the registry instead of the
# command line: on a first install there is no previous value to pass, and an
# empty quoted argument is not something a -File call can rely on. The installer
# stores the value only after a signed executable is in place, so it always
# names the copy that is installed.
function Get-InstalledThumbprint {
  $entry = Get-ItemProperty -Path $AppKey -Name 'CertThumbprint' -ErrorAction SilentlyContinue
  if (-not $entry) { return '' }
  return [string]$entry.CertThumbprint
}

# Removing both stores keeps a failed transaction from leaving a trusted root
# behind. Callers pass thumbprints they own, so a missing cert is not an error.
function Remove-BongoCatCertificate([string]$Thumbprint) {
  if (-not $Thumbprint) { return }
  Remove-Item "Cert:\LocalMachine\Root\$Thumbprint" -Force -ErrorAction SilentlyContinue
  Remove-Item "Cert:\LocalMachine\My\$Thumbprint" -DeleteKey -Force -ErrorAction SilentlyContinue
}

# Root certificates left by an interrupted update or an older installation are
# not referenced by the registry anymore. Keep only the public root that is about
# to become current; the uninstaller keeps none, so every certificate this
# application owns is removed, and a failed install keeps the thumbprint of the
# copy that is still installed, so a working update target keeps its trust
# anchor. Private keys in My are never kept: the installed executable needs only
# the public root.
# Errors are ignored: cleanup must not turn a successful install or uninstall
# into a failure.
function Remove-OrphanBongoCatCertificates([string]$KeepThumbprint) {
  # Root holds the public trust anchor. Keep only the certificate named by the
  # registry so the installed executable stays trusted.
  Get-ChildItem 'Cert:\LocalMachine\Root' -ErrorAction SilentlyContinue |
      Where-Object { $_.Subject -eq $BongoCatSubject -and $_.Thumbprint -ne $KeepThumbprint } |
      ForEach-Object { Remove-BongoCatCertificate $_.Thumbprint }

  # My holds private keys and is only needed while signing. Never keep a key:
  # a trusted root with a live key breaks the installer's central invariant.
  # Remove only from My, so a kept Root certificate is not deleted with it.
  Get-ChildItem 'Cert:\LocalMachine\My' -ErrorAction SilentlyContinue |
      Where-Object { $_.Subject -eq $BongoCatSubject } |
      ForEach-Object {
        Remove-Item "Cert:\LocalMachine\My\$($_.Thumbprint)" -DeleteKey -Force -ErrorAction SilentlyContinue
      }
}

$cert = $null
$imported = $false
$cer = $null

try {
  # The uninstaller has no installed copy of this script, so it extracts it
  # from the uninstaller itself and runs with -Cleanup. This removes every
  # certificate ever installed by BongoCat, not only the recorded thumbprint.
  # An install that failed after the root was imported runs the same cleanup
  # with -KeepInstalled so the previously installed copy stays trusted.
  if ($Cleanup) {
    $keep = ''
    if ($KeepInstalled) { $keep = Get-InstalledThumbprint }
    Remove-OrphanBongoCatCertificates $keep

    # Cleanup is best effort, but a surviving key breaks the invariant that makes
    # the trusted root harmless. Do not fail the uninstall; report it instead.
    $remainingKeys = @(Get-ChildItem 'Cert:\LocalMachine\My' -ErrorAction SilentlyContinue |
        Where-Object { $_.Subject -eq $BongoCatSubject })
    if ($remainingKeys.Count -ne 0) {
      Write-Output "Warning: $($remainingKeys.Count) BongoCat certificate(s) with a private key remain in LocalMachine\My"
    }
    exit 0
  }

  # Commit runs after the signed executable has replaced the old one. The new
  # thumbprint must be stored and read back before the previous certificate is
  # retired; if the registry write fails, the old certificate stays in place so
  # the previous executable keeps its trust anchor.
  if ($Commit) {
    if (-not $ThumbprintFile -or -not (Test-Path -LiteralPath $ThumbprintFile)) {
      throw 'Thumbprint file is missing'
    }
    $newThumbprint = (Get-Content -LiteralPath $ThumbprintFile -Raw).Trim()
    if (-not $newThumbprint) { throw 'Thumbprint file is empty' }

    # Read the previous value before it is overwritten. It is the certificate
    # that must be retired, and on a first install there is none.
    $oldThumbprint = Get-InstalledThumbprint

    New-Item -Path $AppKey -Force | Out-Null
    New-ItemProperty -Path $AppKey -Name CertThumbprint `
        -Value $newThumbprint -PropertyType String -Force | Out-Null
    if ((Get-ItemProperty -Path $AppKey -Name CertThumbprint).CertThumbprint -ne $newThumbprint) {
      throw 'Could not store the certificate thumbprint'
    }

    if ($oldThumbprint -and $oldThumbprint -ne $newThumbprint) {
      Remove-BongoCatCertificate $oldThumbprint
    }
    Remove-OrphanBongoCatCertificates $newThumbprint

    # The update has already succeeded, so a surviving key is a warning, not a
    # rollback. The next update or the uninstaller will try again.
    $remainingKeys = @(Get-ChildItem 'Cert:\LocalMachine\My' -ErrorAction SilentlyContinue |
        Where-Object { $_.Subject -eq $BongoCatSubject })
    if ($remainingKeys.Count -ne 0) {
      Write-Output "Warning: $($remainingKeys.Count) BongoCat certificate(s) with a private key remain in LocalMachine\My"
    }
    exit 0
  }

  if (-not $Exe) { throw 'No executable specified' }
  if (-not $ThumbprintFile) { throw 'No thumbprint file specified' }
  # The hash binds the executable to the copy the build hashed. An absent value
  # would skip the check instead of failing, so signing requires it.
  if (-not $ExpectedSha256) { throw 'No expected hash specified' }
  if ($ExpectedSha256 -notmatch '^[0-9a-fA-F]{64}$') { throw 'Expected hash is not a SHA-256 value' }

  $actual = (Get-FileHash -LiteralPath $Exe -Algorithm SHA256).Hash
  if (-not [string]::Equals($actual, $ExpectedSha256, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw 'Hash mismatch'
  }

  $cert = New-SelfSignedCertificate -Type CodeSigningCert `
      -Subject 'CN=BongoCat Local Signing' `
      -CertStoreLocation Cert:\LocalMachine\My `
      -KeyAlgorithm RSA -KeyLength 3072 -KeyExportPolicy NonExportable `
      -NotBefore (Get-Date).AddDays(-1) -NotAfter (Get-Date).AddYears(25)

  # The .cer file is written next to the thumbprint file, inside the staging
  # directory the installer has already protected. Exporting to %TEMP% would let
  # the unelevated user replace the file between export and import and install
  # their own root certificate.
  $cer = Join-Path (Split-Path -Parent $ThumbprintFile) "$($cert.Thumbprint).cer"
  Export-Certificate -Cert $cert -FilePath $cer | Out-Null
  Import-Certificate -FilePath $cer -CertStoreLocation Cert:\LocalMachine\Root | Out-Null
  $imported = $true
  Remove-Item -LiteralPath $cer
  $cer = $null

  Set-AuthenticodeSignature -LiteralPath $Exe -Certificate $cert -HashAlgorithm SHA256 | Out-Null
  if ((Get-AuthenticodeSignature -LiteralPath $Exe).Status -ne 'Valid') { throw 'Signature invalid' }

  # The trusted root is harmless only while the private key is gone. Delete the
  # key explicitly and fail if it survives: the finally block ignores errors, and
  # exit 0 would otherwise report success with the key still in My.
  $thumbprint = $cert.Thumbprint
  Remove-Item "Cert:\LocalMachine\My\$thumbprint" -DeleteKey -Force -ErrorAction SilentlyContinue
  if (Test-Path "Cert:\LocalMachine\My\$thumbprint") {
    throw 'The signing key could not be removed'
  }

  # The installer publishes this thumbprint only after it has moved the signed
  # executable into place. Keep $cert set until the file is written, so a failed
  # write still runs the catch block that removes the imported root.
  Set-Content -LiteralPath $ThumbprintFile -Value $thumbprint -NoNewline -Encoding ASCII
  $cert = $null   # the certificate is gone; finally must not mask the result
  exit 0
}
catch {
  if ($imported -and $cert) {
    Remove-BongoCatCertificate $cert.Thumbprint
  }
  Write-Output "Signing failed: $($_.Exception.Message)"
  exit 1
}
finally {
  if ($cer) {
    Remove-Item -LiteralPath $cer -Force -ErrorAction SilentlyContinue
  }
  if ($cert) {
    Remove-Item "Cert:\LocalMachine\My\$($cert.Thumbprint)" -DeleteKey -Force -ErrorAction SilentlyContinue
  }
}
