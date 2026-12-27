# Signieren der Windows-Programme - für alle FK-Produkte gleich (DAW, Plugins, künftige Programme).
# Eingebunden mit ". <DAW-Repo>\dist\windows\sign.ps1". Dieses Skript ist nur die Brücke zu
# dist\sign\fksign.py; dort stehen Regeln (policy.json), Anbieter, Prüfung und Bericht.
#
#   Invoke-FkSign @(Ordner oder Dateien) [-Product KEY] [-Track T]     signieren und prüfen
#   Complete-FkSign -Product KEY -Version V -Files @(Pakete) -Out DIR  Schlussprüfung + Bericht
#   Get-FkSignInnoArgs -Product KEY                                    Schalter für ISCC (Deinstaller)
#
# Eingestellt über Umgebungsvariablen (GitHub: Variablen des Repos, keine Secrets):
#   FK_SIGN_PROVIDER   azure-artifact-signing (leer: nichts eingerichtet)
#   FK_SIGN_ENDPOINT   z. B. https://weu.codesigning.azure.net
#   FK_SIGN_ACCOUNT, FK_SIGN_PROFILE, FK_SIGN_PUBLISHER, FK_SIGN_DLIB
#   FK_SIGN_ENFORCE    1: ohne gültige Signatur bricht der Lauf ab (Pflicht nach policy.json)
# Angemeldet wird vorher im Workflow mit azure/login (OIDC), siehe dist\sign\README.md.
#
# Reife (Track): FK_SIGN_TRACK, sonst FK_RELEASE_CHANNEL, sonst "dev" (lokaler Build: nie signiert).
# Solange FK_SIGN_ENFORCE nicht gesetzt ist, scheitert kein Lauf am Signieren (Einführung).

$script:FkSignTool = Join-Path (Split-Path $PSScriptRoot -Parent) 'sign\fksign.py'

function Get-FkSignPython {
    foreach ($name in @('python3', 'python', 'py')) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
    }
    return $null
}

function Get-FkSignTrack([string]$Track) {
    if ($Track) { return $Track }
    if ($env:FK_SIGN_TRACK) { return $env:FK_SIGN_TRACK }
    if ($env:FK_RELEASE_CHANNEL) { return $env:FK_RELEASE_CHANNEL }
    return 'dev'
}

function Get-FkSignProduct([string]$Product) {
    if ($Product) { return $Product }
    if ($env:FK_SIGN_PRODUCT) { return $env:FK_SIGN_PRODUCT }
    return 'unbekannt'
}

# Signiert Dateien und alle Programme in Ordnern (.exe, .dll, das Binary im .vst3-Bundle; erkannt am
# Inhalt). Rückgabe: $true, wenn der Lauf weitergehen darf. Ist Signieren Pflicht und eingeschaltet
# und gelingt es nicht, bricht die Funktion ab (throw): kein halb signiertes Release.
function Invoke-FkSign([string[]]$Paths, [string]$Product = '', [string]$Track = '') {
    $existing = @($Paths | Where-Object { $_ -and (Test-Path $_) })
    if (-not $existing) { return $false }
    $py = Get-FkSignPython
    if (-not $py -or -not (Test-Path $script:FkSignTool)) {
        if ($env:FK_SIGN_ENFORCE -eq '1') { throw 'Signieren ist Pflicht, aber Python oder dist\sign\fksign.py fehlt.' }
        Write-Host '    Signieren: Python oder fksign.py fehlt, unsigniert'
        return $false
    }
    & $py $script:FkSignTool sign --product (Get-FkSignProduct $Product) --track (Get-FkSignTrack $Track) @existing | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Signieren ist für dieses Release Pflicht und fehlgeschlagen (siehe oben).' }
    return $true
}

# Schlussprüfung der fertigen Pakete (Installer, Zip): jede Datei noch einmal geprüft, wie sie
# heruntergeladen wird. Schreibt <produkt>-<version>-windows.signing.json nach -Out und gibt den
# Bericht zurück ($null, wenn nicht geprüft werden konnte). Bricht ab, wenn Signieren Pflicht ist.
function Complete-FkSign([string]$Product, [string]$Version, [string[]]$Files, [string]$Out, [string]$Track = '') {
    $existing = @($Files | Where-Object { $_ -and (Test-Path $_) })
    $py = Get-FkSignPython
    if (-not $existing -or -not $py -or -not (Test-Path $script:FkSignTool)) { return $null }
    & $py $script:FkSignTool verify --product $Product --track (Get-FkSignTrack $Track) --version $Version --out $Out @existing | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Schlussprüfung der Signaturen fehlgeschlagen: Dieses Release wird nicht veröffentlicht.' }
    $report = Join-Path $Out "$Product-$Version-windows.signing.json"
    if (Test-Path $report) { return Get-Content -Raw -Encoding utf8 $report | ConvertFrom-Json }
    return $null
}

# Stand eines Pakets im Bericht: 'signed' oder 'none' (für --signature im Manifest).
function Get-FkSignState($Report, [string]$FileName) {
    if (-not $Report) { return 'none' }
    $entry = $Report.packages | Where-Object { $_.filename -eq $FileName } | Select-Object -First 1
    if ($entry -and $entry.state -eq 'signed') { return 'signed' }
    return 'none'
}

# Schalter für ISCC: Inno Setup signiert damit auch den Deinstaller (und den Installer selbst).
# Im Skript dazu: "#ifdef FkSign" -> SignTool=fksign $f. Leer, wenn nichts eingerichtet ist.
function Get-FkSignInnoArgs([string]$Product = '', [string]$Track = '') {
    $py = Get-FkSignPython
    if (-not $py -or -not (Test-Path $script:FkSignTool)) { return @() }
    if (-not ($env:FK_SIGN_PROVIDER -or $env:FK_SIGN_ENDPOINT)) { return @() }
    $command = "`$q$py`$q `$q$($script:FkSignTool)`$q sign --product $(Get-FkSignProduct $Product) --track $(Get-FkSignTrack $Track) `$f"
    return @("/Sfksign=$command", '/DFkSign=1')
}
