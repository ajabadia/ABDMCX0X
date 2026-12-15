param(
    [string]$SourceDir = "",
    [string]$OutDir = "",
    [ValidateSet("smart", "split", "all")]
    [string]$Mode = "smart",
    [switch]$AlsoWebUi,
    [switch]$Overwrite,
    [switch]$DryRun,
    [int]$Limit = 0
)

$nmmDir = "D:\desarrollos\ABDSynths\ABDNeuModMakr"
$cliArgs = @("tsx", "scripts/convert-emulator1-library.ts", "--mode", $Mode)
if ($SourceDir) { $cliArgs += @("--src", $SourceDir) }
if ($OutDir) { $cliArgs += @("--out", $OutDir) }
if ($AlsoWebUi) { $cliArgs += "--also-webui" }
if ($Overwrite) { $cliArgs += "--overwrite" }
if ($DryRun) { $cliArgs += "--dry-run" }
if ($Limit -gt 0) { $cliArgs += @("--limit", "$Limit") }

Push-Location $nmmDir
try {
    & npx @cliArgs
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
