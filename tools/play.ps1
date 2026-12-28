# Special Nights launcher (Windows PowerShell 5.1 or newer).
# Arrow keys move, Space or Enter picks, Esc goes back. Started by play.bat.

$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
$Game = Join-Path $Root 'build-msvc-x86\Release\ctr_native.exe'
$SettingsFile = Join-Path $Root 'play-settings.json'
$GameSettingsFile = Join-Path $Root 'graphics-settings.txt'

# Names as the game's --track / --character options know them.
$Tracks = @(
    @{ Name = 'Crash Cove';      Arg = 'crashcove' },
    @{ Name = 'Roo''s Tubes';    Arg = 'roostubes' },
    @{ Name = 'Tiger Temple';    Arg = 'tigertemple' },
    @{ Name = 'Coco Park';       Arg = 'cocopark' },
    @{ Name = 'Mystery Caves';   Arg = 'mysterycaves' },
    @{ Name = 'Blizzard Bluff';  Arg = 'blizzardbluff' },
    @{ Name = 'Sewer Speedway';  Arg = 'sewerspeedway' },
    @{ Name = 'Dingo Canyon';    Arg = 'dingocanyon' },
    @{ Name = 'Papu''s Pyramid'; Arg = 'papupyramid' },
    @{ Name = 'Dragon Mines';    Arg = 'dragonmines' },
    @{ Name = 'Polar Pass';      Arg = 'polarpass' },
    @{ Name = 'Cortex Castle';   Arg = 'cortexcastle' },
    @{ Name = 'Tiny Arena';      Arg = 'tinyarena' },
    @{ Name = 'Hot Air Skyway';  Arg = 'hotairskyway' },
    @{ Name = 'N. Gin Labs';     Arg = 'nginlabs' },
    @{ Name = 'Oxide Station';   Arg = 'oxidestation' },
    @{ Name = 'Slide Coliseum';  Arg = 'slidecoliseum' },
    @{ Name = 'Turbo Track';     Arg = 'turbotrack' },
    @{ Name = 'Derek''s Gullet (Slop Cup)'; Arg = 'dereksgullet' }
)

$Characters = @(
    @{ Name = 'Crash';      Arg = 'crash' },
    @{ Name = 'Cortex';     Arg = 'cortex' },
    @{ Name = 'Tiny';       Arg = 'tiny' },
    @{ Name = 'Coco';       Arg = 'coco' },
    @{ Name = 'N. Gin';     Arg = 'ngin' },
    @{ Name = 'Dingodile';  Arg = 'dingodile' },
    @{ Name = 'Polar';      Arg = 'polar' },
    @{ Name = 'Pura';       Arg = 'pura' },
    @{ Name = 'Pinstripe';  Arg = 'pinstripe' },
    @{ Name = 'Papu Papu';  Arg = 'papu' },
    @{ Name = 'Ripper Roo'; Arg = 'roo' },
    @{ Name = 'Komodo Joe'; Arg = 'joe' },
    @{ Name = 'N. Tropy';   Arg = 'ntropy' },
    @{ Name = 'Penta';      Arg = 'penta' },
    @{ Name = 'Fake Crash'; Arg = 'fakecrash' },
    @{ Name = 'Oxide';      Arg = 'oxide' }
)

# The same settings as in the game (main menu, SETTINGS), in the file the game
# keeps them in. Arg: what older launchers kept in play-settings.json instead.
$Options = @(
    @{ Name = 'Fullscreen';                        Word = 'fullscreen';    On = 'on';  Off = 'off'; Arg = '--fullscreen' },
    @{ Name = 'Classic 4:3 picture';               Word = 'widescreen';    On = 'off'; Off = 'on';  Arg = '--4x3' },
    @{ Name = 'Retail kart models in multiplayer'; Word = 'retail-karts';  On = 'on';  Off = 'off'; Arg = '--retail-karts' },
    @{ Name = 'Retail tracks in multiplayer';      Word = 'retail-tracks'; On = 'on';  Off = 'off'; Arg = '--retail-tracks' },
    @{ Name = 'Ray-traced lighting';               Word = 'ray-tracing';   On = 'on';  Off = 'off'; Arg = '--rt' },
    @{ Name = 'Night';                             Word = 'night';         On = 'on';  Off = 'off'; Arg = '--night' }
)

# ---------------------------------------------------------------------------
# The game's settings: lines of a word and its value

function Get-GameLines {
    if (Test-Path $GameSettingsFile) { return @(Get-Content $GameSettingsFile) }
    return @()
}

function Test-Option($Option) {
    $line = "$($Option.Word) $($Option.On)"
    return @(Get-GameLines | Where-Object { $_.Trim() -eq $line }).Count -gt 0
}

function Set-Option($Option, [bool]$On) {
    $value = if ($On) { $Option.On } else { $Option.Off }
    $lines = @(Get-GameLines | Where-Object { ($_.Trim() -split '\s+')[0] -ne $Option.Word })
    $lines += "$($Option.Word) $value"
    Set-Content -Path $GameSettingsFile -Value $lines -Encoding ASCII
}

# ---------------------------------------------------------------------------
# Settings (the last race), kept in play-settings.json

function Read-Settings {
    $s = [pscustomobject]@{ Track = 'crashcove'; Character = 'crash' }
    if (Test-Path $SettingsFile) {
        try {
            $j = Get-Content $SettingsFile -Raw | ConvertFrom-Json
            if ($j.Track) { $s.Track = [string]$j.Track }
            if ($j.Character) { $s.Character = [string]$j.Character }
            if ($null -ne $j.Options) {
                # From an older launcher: hand them over to the game, once.
                foreach ($o in $Options) {
                    if (@($j.Options) -contains $o.Arg) { Set-Option $o $true }
                }
                $s | ConvertTo-Json | Set-Content -Path $SettingsFile -Encoding ASCII
            }
        } catch { }
    }
    return $s
}

function Save-Settings {
    $Settings | ConvertTo-Json | Set-Content -Path $SettingsFile -Encoding ASCII
}

function Find-Index($List, [string]$Arg) {
    for ($i = 0; $i -lt $List.Count; $i++) {
        if ($List[$i].Arg -eq $Arg) { return $i }
    }
    return 0
}

function Get-Name($List, [string]$Arg) {
    return $List[(Find-Index $List $Arg)].Name
}

# ---------------------------------------------------------------------------
# Menus

function Wait-Key([string]$Message = 'Press any key to continue') {
    Write-Host ''
    Write-Host "  $Message" -ForegroundColor DarkGray
    [void][Console]::ReadKey($true)
}

# Returns the picked index, or -1 for Esc.
function Select-Item([string]$Title, [string[]]$Items, [int]$Start = 0, [string[]]$Subtitle = @()) {
    $index = [Math]::Max(0, [Math]::Min($Start, $Items.Count - 1))
    while ($true) {
        Clear-Host
        Write-Host ''
        Write-Host "  $Title" -ForegroundColor Yellow
        foreach ($line in $Subtitle) { Write-Host "  $line" -ForegroundColor DarkGray }
        Write-Host ''
        for ($i = 0; $i -lt $Items.Count; $i++) {
            if ($i -eq $index) {
                Write-Host ("  > " + $Items[$i] + " ") -ForegroundColor Black -BackgroundColor Yellow
            } else {
                Write-Host ("    " + $Items[$i])
            }
        }
        Write-Host ''
        Write-Host '  Up/Down: move    Space/Enter: pick    Esc: back' -ForegroundColor DarkGray

        $key = [Console]::ReadKey($true)
        switch ($key.Key) {
            'UpArrow'   { $index = ($index - 1 + $Items.Count) % $Items.Count }
            'DownArrow' { $index = ($index + 1) % $Items.Count }
            'Home'      { $index = 0 }
            'End'       { $index = $Items.Count - 1 }
            'Spacebar'  { return $index }
            'Enter'     { return $index }
            'Escape'    { return -1 }
        }
    }
}

# ---------------------------------------------------------------------------
# Actions

# A plain PowerShell window usually has no cmake on PATH (a Visual Studio
# Developer prompt does). Find the CMake that ships with Visual Studio, or a
# standalone install, and put it on PATH for the build.
function Initialize-CMake {
    if (Get-Command cmake -ErrorAction SilentlyContinue) { return $true }

    $candidates = @()
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $vsPaths = & $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        foreach ($vs in @($vsPaths)) {
            if ($vs) { $candidates += Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin' }
        }
    }
    $candidates += Join-Path $env:ProgramFiles 'CMake\bin'

    foreach ($dir in $candidates) {
        if (Test-Path (Join-Path $dir 'cmake.exe')) {
            $env:PATH = "$dir;$env:PATH"
            Write-Host "  Using CMake from $dir" -ForegroundColor DarkGray
            return $true
        }
    }

    Write-Host ''
    Write-Host '  CMake was not found. Install Visual Studio 2022 (or Build Tools) with the' -ForegroundColor Red
    Write-Host '  "Desktop development with C++" workload, which includes CMake.' -ForegroundColor Red
    return $false
}

function Invoke-UpdateAndBuild {
    Clear-Host
    Write-Host '=== git pull ===' -ForegroundColor Cyan
    & git pull --ff-only | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Wait-Key 'git pull failed (see above). Press any key to choose what to do.'
        $pick = Select-Item 'git pull failed: local changes, or no network' @('Build what I have anyway', 'Back to the menu')
        if ($pick -ne 0) { return $false }
    }

    Write-Host ''
    Write-Host '=== build ===' -ForegroundColor Cyan
    if (-not (Initialize-CMake)) {
        Wait-Key
        return $false
    }
    & cmd.exe /c build-msvc.bat | Out-Host
    if ($LASTEXITCODE -ne 0) {
        Write-Host ''
        Write-Host '  The build failed: see the messages above.' -ForegroundColor Red
        Wait-Key
        return $false
    }
    return $true
}

function Start-Game([string[]]$Extra = @()) {
    if (-not (Test-Path $Game)) {
        Clear-Host
        Write-Host ''
        Write-Host '  The game is not built yet: pick an option with "build" first.' -ForegroundColor Red
        Wait-Key
        return
    }

    Clear-Host
    Write-Host "  Starting the game $($Extra -join ' ')" -ForegroundColor Cyan
    $report = Join-Path $Root 'crash-report.txt'
    $started = Get-Date
    & $Game @Extra | Out-Host
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        Write-Host ''
        Write-Host ('  The game exited with an error (0x{0:X8}). The log is "Crash Team Racing.log".' -f $code) -ForegroundColor Red
        if ((Test-Path $report) -and ((Get-Item $report).LastWriteTime -ge $started)) {
            Write-Host '  It crashed. What it says about where:' -ForegroundColor Red
            Write-Host ''
            Get-Content $report -TotalCount 40 | Out-Host
            Write-Host ''
            Write-Host "  The whole report: $report" -ForegroundColor Yellow
        }
        Wait-Key
    }
}

function Start-Race {
    $track = Select-Item 'Pick a track' @($Tracks | ForEach-Object { $_.Name }) (Find-Index $Tracks $Settings.Track)
    if ($track -lt 0) { return }
    $character = Select-Item "Pick a character for $($Tracks[$track].Name)" @($Characters | ForEach-Object { $_.Name }) (Find-Index $Characters $Settings.Character)
    if ($character -lt 0) { return }

    $Settings.Track = $Tracks[$track].Arg
    $Settings.Character = $Characters[$character].Arg
    Save-Settings
    Start-Game @('--track', $Settings.Track, '--character', $Settings.Character)
}

function Edit-Options {
    $index = 0
    while ($true) {
        $items = @()
        foreach ($o in $Options) {
            $mark = if (Test-Option $o) { '[x]' } else { '[ ]' }
            $items += "$mark $($o.Name)"
        }
        $items += 'Done'

        $index = Select-Item 'Game options (Space or Enter toggles)' $items $index @('There are more in the game: main menu, SETTINGS')
        if (($index -lt 0) -or ($index -eq $Options.Count)) { return }

        Set-Option $Options[$index] (-not (Test-Option $Options[$index]))
    }
}

# ---------------------------------------------------------------------------
# Main menu

$Settings = Read-Settings
$cursorWasVisible = $true
try { $cursorWasVisible = [Console]::CursorVisible; [Console]::CursorVisible = $false } catch { }

try {
    $menu = @(
        'Update + build + play',
        'Update + build + race',
        'Play',
        'Race',
        'Game options',
        'Quit'
    )
    $index = 0
    $running = $true
    while ($running) {
        $optionNames = @($Options | Where-Object { Test-Option $_ } | ForEach-Object { $_.Name })
        $subtitle = @(
            "Last race: $(Get-Name $Tracks $Settings.Track) as $(Get-Name $Characters $Settings.Character)",
            "Options:   $(if ($optionNames.Count -gt 0) { $optionNames -join ', ' } else { 'none' })"
        )
        $index = Select-Item 'SPESSU NIGHT' $menu $index $subtitle
        switch ($index) {
            0 { if (Invoke-UpdateAndBuild) { Start-Game } }
            1 { if (Invoke-UpdateAndBuild) { Start-Race } }
            2 { Start-Game }
            3 { Start-Race }
            4 { Edit-Options }
            default { $running = $false }
        }
        if ($index -lt 0) { $index = 0 }
    }
} finally {
    try { [Console]::CursorVisible = $cursorWasVisible } catch { }
    Clear-Host
}
