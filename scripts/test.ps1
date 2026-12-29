param(
    [switch]$Release
)

$ErrorActionPreference = "Stop"

if (-not (Get-Command blood -ErrorAction SilentlyContinue)) {
    Write-Error "blood compiler not found on PATH. Add Blood's bin directory to PATH and set BLOOD_CC to clang."
    exit 1
}

$RepoRoot = Split-Path -Parent $PSScriptRoot
$TmpDir = Join-Path $RepoRoot ".tmp-test"
$Exe = Join-Path $TmpDir "biopsy.exe"
$PreviewDir = Join-Path $TmpDir "preview"
$DaemonProc = $null

function Invoke-Stage {
    param(
        [string]$Name,
        [scriptblock]$Action
    )
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    & $Action
    $sw.Stop()
    Write-Host ("  [ok] {0,-26} {1,7:F0} ms" -f $Name, $sw.Elapsed.TotalMilliseconds)
    return $sw.Elapsed.TotalMilliseconds
}

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

public static class BiopsyTestWin32 {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindowW(string lpClassName, IntPtr lpWindowName);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool PostMessageW(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
"@

function Wait-Window {
    param([string]$ClassName, [int]$TimeoutMs = 4000)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        $h = [BiopsyTestWin32]::FindWindowW($ClassName, [IntPtr]::Zero)
        if ($h -ne [IntPtr]::Zero) { return $h }
        Start-Sleep -Milliseconds 15
    }
    return [IntPtr]::Zero
}

function Wait-VisibleWindow {
    param([string]$ClassName, [int]$TimeoutMs = 4000)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        $h = [BiopsyTestWin32]::FindWindowW($ClassName, [IntPtr]::Zero)
        if ($h -ne [IntPtr]::Zero -and [BiopsyTestWin32]::IsWindowVisible($h)) { return $h }
        Start-Sleep -Milliseconds 15
    }
    return [IntPtr]::Zero
}

function Wait-HiddenWindow {
    param([IntPtr]$Hwnd, [int]$TimeoutMs = 3000)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        if (-not [BiopsyTestWin32]::IsWindowVisible($Hwnd)) { return $true }
        Start-Sleep -Milliseconds 15
    }
    return $false
}

function Wait-WindowGone {
    param([string]$ClassName, [int]$TimeoutMs = 3000)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        if ([BiopsyTestWin32]::FindWindowW($ClassName, [IntPtr]::Zero) -eq [IntPtr]::Zero) { return $true }
        Start-Sleep -Milliseconds 15
    }
    return $false
}

$TotalSw = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location $RepoRoot
try {
    if (Test-Path $TmpDir) {
        Remove-Item -Recurse -Force $TmpDir
    }
    New-Item -ItemType Directory -Path $TmpDir -Force | Out-Null

    $modeLabel = if ($Release) { "release" } else { "dev" }
    Write-Host "biopsy fast offscreen test suite ($modeLabel)"

    $null = Invoke-Stage "blood check" {
        blood check
        if ($LASTEXITCODE -ne 0) { throw "blood check failed ($LASTEXITCODE)" }
    }

    $null = Invoke-Stage "blood test (native)" {
        blood test --engine native
        if ($LASTEXITCODE -ne 0) { throw "blood test --engine native failed ($LASTEXITCODE)" }
    }

    $null = Invoke-Stage "blood build ($modeLabel)" {
        if ($Release) {
            blood build --release --lto full -o $Exe
        } else {
            blood build -o $Exe
        }
        if ($LASTEXITCODE -ne 0) { throw "blood build failed ($LASTEXITCODE)" }
        if (-not (Test-Path $Exe)) { throw "expected built binary at $Exe" }
    }

    $null = Invoke-Stage "smoke: screens + capture" {
        $scr = & $Exe screens --json
        if ($LASTEXITCODE -ne 0 -or $scr -notmatch '"ok":true') {
            throw "screens --json failed: $scr"
        }
        $cap = & $Exe capture --rect 0,0,64,64 --no-clipboard --no-save --json
        if ($LASTEXITCODE -ne 0 -or $cap -notmatch '"ok":true') {
            throw "capture --json failed: $cap"
        }
    }

    $null = Invoke-Stage "smoke: preview renders" {
        $null = & $Exe preview $PreviewDir
        if ($LASTEXITCODE -ne 0) { throw "preview failed ($LASTEXITCODE)" }
        foreach ($name in @("overlay.png", "markup.png", "card.png")) {
            $p = Join-Path $PreviewDir $name
            if (-not (Test-Path $p)) { throw "missing preview $p" }
            $len = (Get-Item $p).Length
            if ($len -le 1000) { throw "preview $name too small ($len B)" }
        }
    }

    $null = Invoke-Stage "smoke: offscreen overlay" {
        $DaemonProc = Start-Process -FilePath $Exe -ArgumentList @("daemon", "--no-hooks", "--offscreen") -WindowStyle Hidden -PassThru
        $dh = Wait-Window -ClassName "biopsy.daemon" -TimeoutMs 5000
        if ($dh -eq [IntPtr]::Zero) { throw "biopsy.daemon window did not appear" }

        $null = & $Exe capture region
        if ($LASTEXITCODE -ne 0) { throw "capture region IPC failed ($LASTEXITCODE)" }

        $ov = Wait-VisibleWindow -ClassName "biopsy.overlay" -TimeoutMs 4000
        if ($ov -eq [IntPtr]::Zero) { throw "biopsy.overlay window did not become visible" }

        $rect = New-Object BiopsyTestWin32+RECT
        $gotRect = [BiopsyTestWin32]::GetWindowRect($ov, [ref]$rect)
        if (-not $gotRect) { throw "GetWindowRect failed for biopsy.overlay" }
        if ($rect.Left -gt -10000) {
            throw "offscreen overlay leaked onto screen (Left=$($rect.Left), Top=$($rect.Top))"
        }

        $WM_KEYDOWN = 0x0100
        $VK_ESCAPE = 0x1B
        $null = [BiopsyTestWin32]::PostMessageW($ov, $WM_KEYDOWN, [IntPtr]$VK_ESCAPE, [IntPtr]::Zero)
        if (-not (Wait-HiddenWindow -Hwnd $ov -TimeoutMs 3000)) {
            throw "biopsy.overlay did not hide on Escape"
        }

        $null = & $Exe quit
        if (-not (Wait-WindowGone -ClassName "biopsy.daemon" -TimeoutMs 3000)) {
            throw "biopsy.daemon did not exit on quit"
        }
        if ($DaemonProc -and -not $DaemonProc.HasExited) {
            $DaemonProc.WaitForExit(2000) | Out-Null
        }
        $DaemonProc = $null
    }

    $TotalSw.Stop()
    $bytes = (Get-Item $Exe).Length
    Write-Host ("passed ({0} B binary, total {1:F0} ms, zero main-screen disruption)" -f $bytes, $TotalSw.Elapsed.TotalMilliseconds)
}
finally {
    if ($DaemonProc -and -not $DaemonProc.HasExited) {
        try { & $Exe quit 2>$null | Out-Null } catch {}
        Start-Sleep -Milliseconds 150
        if (-not $DaemonProc.HasExited) {
            Stop-Process -Id $DaemonProc.Id -Force -ErrorAction SilentlyContinue
        }
    }
    Pop-Location
    if (Test-Path $TmpDir) {
        Remove-Item -Recurse -Force $TmpDir -ErrorAction SilentlyContinue
    }
}
