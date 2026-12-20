$ErrorActionPreference = "Stop"

$exe = Join-Path $env:GITHUB_WORKSPACE "build/updater/Release/VeyraUpdater.exe"
if (-not (Test-Path $exe -PathType Leaf)) { throw "Updater executable missing: $exe" }

$package = Join-Path $env:GITHUB_WORKSPACE "build/updater/package"
New-Item -ItemType Directory -Force -Path $package | Out-Null
Copy-Item $exe $package -Force
Copy-Item "updater/manifest.schema.json" $package -Force

$licenses = Join-Path $package "licenses"
New-Item -ItemType Directory -Force -Path $licenses | Out-Null
$monocypherLicense = Join-Path $env:GITHUB_WORKSPACE "build/updater/_deps/monocypher-src/LICENCE.md"
$jsonLicense = Join-Path $env:GITHUB_WORKSPACE "build/updater/_deps/nlohmann_json-src/LICENSE.MIT"
foreach ($license in @($monocypherLicense, $jsonLicense)) {
    if (-not (Test-Path $license -PathType Leaf)) { throw "Third-party license is missing: $license" }
}
Copy-Item $monocypherLicense (Join-Path $licenses "Monocypher-LICENCE.md") -Force
Copy-Item $jsonLicense (Join-Path $licenses "nlohmann-json-LICENSE.MIT") -Force
Copy-Item "updater/THIRD_PARTY_NOTICES.md" $package -Force

@'
Veyra Updater 0.1.0 — Windows x64 verification and ZIP staging prototype
The executable validates local signed release manifests, verifies the
Ed25519 signature and package SHA-256/size, and can inspect/extract the
signed ZIP inventory into a fresh staging folder with per-file re-hashing.
It does not modify the active installation or perform apply/rollback.
A trusted public key must come from trusted local configuration; never
copy a key from the manifest or update bundle.
'@ | Set-Content (Join-Path $package "README.txt") -Encoding utf8

function Invoke-UpdaterSmokeTest {
    param(
        [Parameter(Mandatory = $true)][string]$Executable,
        [Parameter(Mandatory = $true)][string[]]$ArgumentList,
        [Parameter(Mandatory = $true)][int]$ExpectedExitCode,
        [string]$ExpectedOutput
    )

    $testName = [Guid]::NewGuid().ToString("N")
    $stdoutPath = Join-Path $env:RUNNER_TEMP "$testName.stdout.txt"
    $stderrPath = Join-Path $env:RUNNER_TEMP "$testName.stderr.txt"
    $process = Start-Process -FilePath $Executable -ArgumentList $ArgumentList -Wait -PassThru -NoNewWindow -RedirectStandardOutput $stdoutPath -RedirectStandardError $stderrPath
    $stdout = if (Test-Path $stdoutPath) { Get-Content $stdoutPath -Raw } else { "" }
    $stderr = if (Test-Path $stderrPath) { Get-Content $stderrPath -Raw } else { "" }
    $combined = $stdout + [Environment]::NewLine + $stderr

    if ($process.ExitCode -ne $ExpectedExitCode) {
        throw ("Updater smoke test returned " + $process.ExitCode + ", expected " + $ExpectedExitCode + "." + [Environment]::NewLine + $combined)
    }
    if ($ExpectedOutput -and $combined -notmatch [regex]::Escape($ExpectedOutput)) {
        throw ("Updater smoke test did not print '" + $ExpectedOutput + "'." + [Environment]::NewLine + $combined)
    }

    Remove-Item $stdoutPath, $stderrPath -Force -ErrorAction SilentlyContinue
    return $combined
}

$help = Invoke-UpdaterSmokeTest -Executable $exe -ArgumentList @("--help") -ExpectedExitCode 0 -ExpectedOutput "verify-local"
foreach ($requiredCommand in @("stage-bundle", "inspect-install")) {
    if ($help -notmatch [regex]::Escape($requiredCommand)) { throw "Updater help output is missing command '$requiredCommand'." }
}

$fakeRoot = Join-Path $env:RUNNER_TEMP "veyra-layout-smoke"
foreach ($directory in @("editor", "runtime", "updater")) {
    New-Item -ItemType Directory -Force -Path (Join-Path $fakeRoot $directory) | Out-Null
}
foreach ($relativeExecutable in @("editor\VeyraEditor.exe", "runtime\VeyraRuntime.exe", "updater\VeyraUpdater.exe")) {
    Set-Content -Path (Join-Path $fakeRoot $relativeExecutable) -Value "layout-smoke-test" -Encoding ascii
}
Invoke-UpdaterSmokeTest -Executable $exe -ArgumentList @("inspect-install", "--install-root", $fakeRoot) -ExpectedExitCode 0 -ExpectedOutput "Veyra installation layout validated" | Out-Null

# Use an existing profile directory so the test reaches the USERPROFILE
# allow-list policy rather than passing only because a directory is missing.
$rejectedRoot = Join-Path $env:USERPROFILE "VeyraUpdaterRejectedRootSmoke"
New-Item -ItemType Directory -Force -Path $rejectedRoot | Out-Null
Invoke-UpdaterSmokeTest -Executable $exe -ArgumentList @("inspect-install", "--install-root", $rejectedRoot) -ExpectedExitCode 7 -ExpectedOutput "Installation root rejected" | Out-Null

Write-Host "Updater package, CLI, accepted-layout, and rejected-profile-root smoke tests passed."
