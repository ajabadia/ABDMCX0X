param(
  [string]$InDir = "D:\desarrollos\ABDSynths\_RESOURCES\E-MU\emulator I",
  [string]$OutDir = "D:\desarrollos\ABDSynths\ABDMCX0X\WebUI\public\banks\emulator_I\sequences"
)

Push-Location "D:\desarrollos\ABDSynths\ABDNeuModMakr"
try {
  npx tsx scripts/extract-emulator1-sequences.ts --in $InDir --out $OutDir
} finally {
  Pop-Location
}
