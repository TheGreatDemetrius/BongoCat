# Verifies the certificate invariant after a manual install, update, or uninstall:
#   Installed: exactly one BongoCat root, no BongoCat private key, the recorded
#              thumbprint matches the root, and the installed executable is signed
#              by that certificate.
#   Removed:   no BongoCat certificate in either store.
# This is a release-checklist check, not part of package.ps1: packaging runs
# before anything is installed.
param(
  [ValidateSet('Installed', 'Removed')]
  [string]$Expect = 'Installed'
)

$ErrorActionPreference = 'Stop'

$BongoCatSubject = 'CN=BongoCat Local Signing'
$AppKey = 'HKLM:\Software\BongoCat'

function Get-BongoCatCertificates([string]$Store) {
  # Do not hide a store access error: a verification script must fail loudly
  # rather than report a clean state it could not read.
  @(Get-ChildItem "Cert:\LocalMachine\$Store" |
      Where-Object { $_.Subject -eq $BongoCatSubject })
}

$failures = [System.Collections.Generic.List[string]]::new()

$root = Get-BongoCatCertificates 'Root'
$my = Get-BongoCatCertificates 'My'

if ($Expect -eq 'Installed') {
  if ($root.Count -ne 1) {
    $failures.Add("Expected one BongoCat certificate in LocalMachine\Root, found $($root.Count).")
  }
  if ($my.Count -ne 0) {
    $failures.Add("Expected no BongoCat private-key certificate in LocalMachine\My, found $($my.Count).")
  }

  $app = Get-ItemProperty -Path $AppKey -ErrorAction SilentlyContinue
  $thumbprint = if ($app) { [string]$app.CertThumbprint } else { '' }
  if (-not $thumbprint) {
    $failures.Add("HKLM\Software\BongoCat\CertThumbprint is missing.")
  } elseif ($root.Count -eq 1 -and $root[0].Thumbprint -ne $thumbprint) {
    $failures.Add("The root thumbprint $($root[0].Thumbprint) does not match the recorded $thumbprint.")
  }

  $location = if ($app) { [string]$app.InstallLocation } else { '' }
  if (-not $location) {
    $failures.Add("HKLM\Software\BongoCat\InstallLocation is missing.")
  } else {
    $exe = Join-Path $location 'BongoCat.exe'
    if (-not (Test-Path -LiteralPath $exe)) {
      $failures.Add("Installed executable not found: $exe")
    } else {
      $signature = Get-AuthenticodeSignature -LiteralPath $exe
      if ($signature.Status -ne 'Valid') {
        $failures.Add("Installed executable signature status is $($signature.Status), expected Valid.")
      } elseif ($thumbprint -and $signature.SignerCertificate.Thumbprint -ne $thumbprint) {
        $failures.Add("Installed executable is signed by $($signature.SignerCertificate.Thumbprint), expected $thumbprint.")
      }
    }
  }
} else {
  if ($root.Count -ne 0) {
    $failures.Add("Expected no BongoCat certificate in LocalMachine\Root, found $($root.Count).")
  }
  if ($my.Count -ne 0) {
    $failures.Add("Expected no BongoCat private-key certificate in LocalMachine\My, found $($my.Count).")
  }
}

if ($failures.Count -ne 0) {
  foreach ($failure in $failures) {
    Write-Output "FAIL: $failure"
  }
  exit 1
}

Write-Output "OK: certificate state matches -Expect $Expect."
exit 0
