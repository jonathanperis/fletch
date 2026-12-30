$ErrorActionPreference = "Stop"

$version = "0.0.22"
$dst = "$HOME\.blood\toolchains\v$version"
$binDir = Join-Path $dst "bin"
$bloodExe = Join-Path $binDir "blood.exe"

$needInstall = -not (Test-Path $bloodExe)
if (-not $needInstall) {
  $installedVer = (& $bloodExe --version 2>&1 | Out-String)
  if ($installedVer -notmatch [regex]::Escape($version)) {
    $needInstall = $true
  }
}
if ($needInstall) {
  $url = "https://github.com/anomalyco/blood/releases/download/v$version/blood-$version-windows-x86_64.zip"
  $expected = "52292dd17861f8f33edab7b8f395e52487d184c5da01c6e2392d2cb2132cfbff"
  $zip = "$env:TEMP\blood.zip"
  for ($attempt = 1; $attempt -le 5; $attempt++) {
    try {
      Invoke-WebRequest -Uri $url -OutFile $zip -TimeoutSec 120
      break
    } catch {
      if ($attempt -eq 5) { throw }
      Start-Sleep -Seconds (2 * $attempt)
    }
  }
  $actual = (Get-FileHash -Algorithm SHA256 -Path $zip).Hash.ToLower()
  if ($actual -ne $expected) {
    Remove-Item -Force -ErrorAction SilentlyContinue $zip
    throw "SHA256 mismatch: expected $expected, got $actual"
  }
  New-Item -ItemType Directory -Force -Path $dst | Out-Null
  Expand-Archive -Path $zip -DestinationPath $dst -Force
  Remove-Item -Force $zip
}

$needInstall = -not (Test-Path $bloodExe)
if (-not $needInstall) {
  $installedVer = (& $bloodExe --version 2>&1 | Out-String)
  if ($installedVer -notmatch [regex]::Escape($version)) {
    $needInstall = $true
  }
}
if ($needInstall) {
  throw "bin\blood.exe not found in archive"
}

if ($env:GITHUB_PATH) {
  Add-Content -Path $env:GITHUB_PATH -Value $binDir
} elseif ($env:PATH -notlike "*$binDir*") {
  $env:PATH = "$binDir;$env:PATH"
}
& $bloodExe --version
