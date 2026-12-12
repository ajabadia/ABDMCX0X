<#
.SYNOPSIS
    Activa WER LocalDumps para McxPhase7SequencerTests.exe, ejecuta el test y deja el .dmp en una ruta fija.

.DESCRIPTION
    Escribe en:
        HKLM\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\McxPhase7SequencerTests.exe
    Los valores de LocalDumps NO se soportan en HKCU (documentado por Microsoft), asi que hace falta
    PowerShell elevado. El script guarda el estado previo, configura DumpFolder/DumpCount/DumpType,
    ejecuta el test, mueve el volcado a logs\dumps\phase7_<fecha>_<codigo>.dmp y restaura el registro.

    Si el proceso cae con 0xC00000FD (stack overflow), WER deja el volcado con pila y esa es la ruta
    que se imprime al final.

.PARAMETER Exe
    Ruta al ejecutable del test. Por defecto usa el mas reciente de build\Debug, build\Release,
    build_headless\Release y build_headless_clean\Release.

.PARAMETER OutDir
    Carpeta donde queda el .dmp. Por defecto <repo>\logs\dumps (logs/ esta en .gitignore).

.PARAMETER DumpType
    2 = volcado completo (por defecto, el que tiene toda la memoria), 1 = mini.

.PARAMETER DumpCount
    Cuantos volcados conserva WER en la carpeta.

.PARAMETER TimeoutSec
    Tiempo maximo de ejecucion del test antes de matarlo (por defecto 1800 s).

.PARAMETER KeepSettings
    No restaura el registro al terminar (deja LocalDumps activo para capturas futuras).

.PARAMETER DryRun
    Solo imprime el plan y el estado actual; no escribe en el registro ni ejecuta el test.

.PARAMETER Yes
    No pide confirmacion interactiva.

.PARAMETER Analyze
    Si cdb.exe esta en el PATH, abre el volcado con !analyze -v y kb.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\capture_phase7_dump.ps1 -DryRun

.EXAMPLE
    # en PowerShell elevado
    powershell -NoProfile -ExecutionPolicy Bypass -File Scripts\capture_phase7_dump.ps1
#>
[CmdletBinding()]
param(
    [string]$Exe,
    [string]$OutDir,
    [ValidateSet(1, 2)][int]$DumpType = 2,
    [int]$DumpCount = 5,
    [int]$TimeoutSec = 1800,
    [switch]$KeepSettings,
    [switch]$DryRun,
    [switch]$Yes,
    [switch]$Analyze
)

$ErrorActionPreference = 'Stop'

$AppName   = 'McxPhase7SequencerTests.exe'
$RepoRoot  = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$LdRoot    = 'HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps'
$AppKey    = Join-Path $LdRoot $AppName
$WerUser   = 'HKCU:\Software\Microsoft\Windows\Windows Error Reporting'
$AeDebug   = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AeDebug'

if (-not $OutDir) { $OutDir = Join-Path $RepoRoot 'logs\dumps' }

if (-not $Exe) {
    $candidates = @(
        (Join-Path $RepoRoot 'build\Debug\McxPhase7SequencerTests.exe'),
        (Join-Path $RepoRoot 'build\Release\McxPhase7SequencerTests.exe'),
        (Join-Path $RepoRoot 'build_headless\Release\McxPhase7SequencerTests.exe'),
        (Join-Path $RepoRoot 'build_headless_clean\Release\McxPhase7SequencerTests.exe')
    ) | Where-Object { Test-Path -LiteralPath $_ }

    if (-not $candidates) { throw "No encuentro $AppName en build*, build_headless* ni build_headless_clean*. Pasa -Exe <ruta>." }
    $Exe = $candidates |
        Sort-Object { (Get-Item -LiteralPath $_).LastWriteTime } -Descending |
        Select-Object -First 1
}

$Exe = (Resolve-Path -LiteralPath $Exe).Path
$ExeDir = Split-Path -Parent $Exe
$ExeStamp = (Get-Item -LiteralPath $Exe).LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss')

function Get-RegSnapshot([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return $null }
    $item = Get-Item -LiteralPath $Path
    $snap = @{}
    foreach ($name in $item.GetValueNames()) {
        $snap[$name] = [pscustomobject]@{ Kind = $item.GetValueKind($name); Data = $item.GetValue($name) }
    }
    return $snap
}

function Set-RegValue([string]$Path, [string]$Name, $Type, $Data) {
    New-ItemProperty -Path $Path -Name $Name -PropertyType $Type -Value $Data -Force | Out-Null
}

function Restore-AppKey([string]$Path, $Snapshot, [bool]$CreatedKey, [bool]$CreatedRoot, [string]$Root) {
    if ($CreatedKey) {
        if (Test-Path -LiteralPath $Path) { Remove-Item -LiteralPath $Path -Recurse -Force -ErrorAction SilentlyContinue }
    }
    elseif ($null -ne $Snapshot) {
        if (Test-Path -LiteralPath $Path) {
            $item = Get-Item -LiteralPath $Path
            foreach ($name in $item.GetValueNames()) {
                if (-not $Snapshot.ContainsKey($name)) { Remove-ItemProperty -Path $Path -Name $name -ErrorAction SilentlyContinue }
            }
            foreach ($name in $Snapshot.Keys) {
                New-ItemProperty -Path $Path -Name $name -PropertyType $Snapshot[$name].Kind -Value $Snapshot[$name].Data -Force | Out-Null
            }
        }
    }
    if ($CreatedRoot -and (Test-Path -LiteralPath $Root)) {
        $children = Get-ChildItem -LiteralPath $Root -ErrorAction SilentlyContinue
        $values = (Get-Item -LiteralPath $Root).GetValueNames()
        if (-not $children -and -not $values) { Remove-Item -LiteralPath $Root -Force -ErrorAction SilentlyContinue }
    }
}

function Format-ExitCode([int]$Code) {
    # 0xC00000FD llega como -1073741571; en PowerShell 5.1 el literal 0xFFFFFFFF es Int32 (-1),
    # asi que se suma 2^32 en vez de enmascarar con -band.
    if ($Code -lt 0) { $unsigned = [uint32]([int64]$Code + 0x100000000) } else { $unsigned = [uint32]$Code }
    return ('0x{0:X8}' -f $unsigned)
}

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)

Write-Host '=== WER LocalDumps para Phase7 ===' -ForegroundColor Cyan
Write-Host ("Ejecutable : {0}" -f $Exe)
Write-Host ("Compilado  : {0}" -f $ExeStamp)
Write-Host ("Volcados en: {0}" -f $OutDir)
Write-Host ("Registro   : {0}" -f $AppKey)
Write-Host ("Valores    : DumpFolder=<OutDir> DumpType={0} DumpCount={1}" -f $DumpType, $DumpCount)
Write-Host ("Elevado    : {0}" -f $isAdmin)
if ($KeepSettings) { Write-Host 'KeepSettings: el registro NO se restaurara al final.' -ForegroundColor Yellow }

$appSnapshot = Get-RegSnapshot $AppKey
if ($null -ne $appSnapshot) {
    Write-Host 'Estado previo de la clave (se restaura al final):'
    foreach ($name in $appSnapshot.Keys) { Write-Host ("  {0} = {1}" -f $name, $appSnapshot[$name].Data) }
}
else {
    Write-Host 'Estado previo: la clave de la aplicacion no existe.'
}

$aeDebugger = (Get-ItemProperty -LiteralPath $AeDebug -Name Debugger -ErrorAction SilentlyContinue).Debugger
if ($aeDebugger) {
    Write-Warning ("AeDebug tiene un depurador configurado ({0}): WER puede no escribir el volcado." -f $aeDebugger)
}
$werSvc = Get-Service -Name WerSvc -ErrorAction SilentlyContinue
if ($werSvc) { Write-Host ("WerSvc     : {0} / {1}" -f $werSvc.Status, $werSvc.StartType) }

if ($DryRun) {
    Write-Host ''
    Write-Host 'DryRun: no se escribe en el registro ni se ejecuta el test.' -ForegroundColor Yellow
    exit 0
}

if (-not $isAdmin) {
    throw 'LocalDumps solo se soporta en HKLM y eso exige elevacion. Abre PowerShell como administrador y repite el comando (o usa -DryRun para ver el plan).'
}

if (-not $Yes) {
    $answer = Read-Host 'Se van a escribir los valores indicados en HKLM y a ejecutar el test. Escribe SI para continuar'
    if ($answer -ne 'SI') { Write-Host 'Cancelado.'; exit 1 }
}

if (-not (Test-Path -LiteralPath $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
$OutDir = (Resolve-Path -LiteralPath $OutDir).Path

$createdRoot = $false
$createdKey = $false
$uiSnapshot = Get-RegSnapshot $WerUser
$uiHadDontShow = $false
$createdWerUser = $false
if ($null -ne $uiSnapshot -and $uiSnapshot.ContainsKey('DontShowUI')) { $uiHadDontShow = $true }

$dumpPath = $null
$exitCode = $null
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$stdoutLog = Join-Path $OutDir ("phase7_{0}.out.log" -f $stamp)
$stderrLog = Join-Path $OutDir ("phase7_{0}.err.log" -f $stamp)

try {
    if (-not (Test-Path -LiteralPath $LdRoot)) {
        New-Item -Path $LdRoot -Force | Out-Null
        $createdRoot = $true
    }
    if (-not (Test-Path -LiteralPath $AppKey)) {
        New-Item -Path $AppKey -Force | Out-Null
        $createdKey = $true
    }

    Set-RegValue $AppKey 'DumpFolder' 'ExpandString' $OutDir
    Set-RegValue $AppKey 'DumpCount'  'DWord'        $DumpCount
    Set-RegValue $AppKey 'DumpType'   'DWord'        $DumpType

    if ($werSvc -and $werSvc.Status -ne 'Running') {
        try { Start-Service -Name WerSvc; Write-Host 'WerSvc arrancado.' }
        catch { Write-Warning ("No se pudo arrancar WerSvc: {0}" -f $_.Exception.Message) }
    }

    # Sin esto, WER puede abrir su dialogo y dejar el proceso esperando.
    if (-not (Test-Path -LiteralPath $WerUser)) { New-Item -Path $WerUser -Force | Out-Null; $createdWerUser = $true }
    Set-RegValue $WerUser 'DontShowUI' 'DWord' 1

    Write-Host ''
    Write-Host ("Ejecutando {0} (limite {1} s)..." -f $AppName, $TimeoutSec) -ForegroundColor Cyan
    $started = Get-Date
    $proc = Start-Process -FilePath $Exe -WorkingDirectory $ExeDir -PassThru `
        -RedirectStandardOutput $stdoutLog -RedirectStandardError $stderrLog
    if (-not $proc.WaitForExit($TimeoutSec * 1000)) {
        Write-Warning ("El test no termino en {0} s; se mata (sin volcado esperado)." -f $TimeoutSec)
        try { $proc.Kill() } catch { }
        $proc.WaitForExit()
    }
    $exitCode = $proc.ExitCode
    $hex = Format-ExitCode $exitCode
    Write-Host ("Codigo de salida: {0} ({1})" -f $exitCode, $hex)

    $dumps = @(Get-ChildItem -LiteralPath $OutDir -Filter '*.dmp' -File |
        Where-Object { $_.LastWriteTime -ge $started.AddSeconds(-2) } |
        Sort-Object LastWriteTime -Descending)

    if ($dumps.Count -gt 0) {
        $final = Join-Path $OutDir ("phase7_{0}_{1}.dmp" -f $stamp, $hex)
        Move-Item -LiteralPath $dumps[0].FullName -Destination $final -Force
        $mb = [math]::Round((Get-Item -LiteralPath $final).Length / 1MB, 1)
        $dumpPath = $final
        Write-Host ''
        Write-Host ("VOLCADO: {0} ({1} MB)" -f $final, $mb) -ForegroundColor Green
        if ($dumps.Count -gt 1) {
            Write-Host ("WER dejo {0} volcados mas en {1}; se conserva el mas reciente." -f ($dumps.Count - 1), $OutDir)
        }
    }
    else {
        Write-Warning 'No aparecio ningun .dmp. Revisa el aviso de AeDebug, el estado de WerSvc y que DumpFolder sea escribible.'
    }
}
finally {
    if (-not $KeepSettings) {
        Restore-AppKey $AppKey $appSnapshot $createdKey $createdRoot $LdRoot
        if ($uiHadDontShow) {
            New-ItemProperty -Path $WerUser -Name 'DontShowUI' -PropertyType 'DWord' -Value $uiSnapshot['DontShowUI'].Data -Force | Out-Null
        }
        else {
            Remove-ItemProperty -Path $WerUser -Name 'DontShowUI' -ErrorAction SilentlyContinue
        }
        if ($createdWerUser -and (Test-Path -LiteralPath $WerUser)) {
            $kids = Get-ChildItem -LiteralPath $WerUser -ErrorAction SilentlyContinue
            if (-not $kids -and -not (Get-Item -LiteralPath $WerUser).GetValueNames()) {
                Remove-Item -LiteralPath $WerUser -Force -ErrorAction SilentlyContinue
            }
        }
        Write-Host 'Registro restaurado al estado previo.'
    }
    else {
        Write-Host 'KeepSettings: LocalDumps queda activo para la proxima ejecucion.' -ForegroundColor Yellow
    }
}

Write-Host ''
Write-Host 'Para analizar el volcado (cuando haya cdb/WinDbg):'
Write-Host ('  cdb -z "{0}" -c "!analyze -v; .ecxr; kb; q"' -f $dumpPath)

if ($Analyze -and $dumpPath) {
    $cdb = Get-Command cdb.exe -ErrorAction SilentlyContinue
    if (-not $cdb) {
        Write-Warning 'No hay cdb.exe en el PATH: instala "Debugging Tools for Windows" y repite con -Analyze.'
    }
    else {
        & $cdb.Source -z $dumpPath -c '!analyze -v; .ecxr; kb; q'
    }
}

if ($dumpPath) { exit 0 }
exit 2
