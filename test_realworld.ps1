# Cato C++ Comprehensive Real-World Verification Test Suite
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

Add-Type @"
using System;
using System.Runtime.InteropServices;

public class WinApi {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern IntPtr FindWindow(string lpClassName, string lpWindowName);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

    [DllImport("user32.dll")]
    public static extern IntPtr SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);

    [StructLayout(LayoutKind.Sequential)]
    public struct RECT {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }
}
"@

$ErrorActionPreference = "Stop"
Write-Host "=== CATO C++ REAL-WORLD VERIFICATION SUITE ===" -ForegroundColor Cyan

# 1. Binary Existence & Metadata
$binPath = "E:\tepu\cato-cpp\build\bin\Cato.exe"
$test1 = if (Test-Path $binPath) { "PASS" } else { "FAIL" }
$binItem = Get-Item $binPath
Write-Host "Test 1 [Binary Existence & Size]: $test1 ($($binItem.Length) bytes, $($binItem.LastWriteTime))"

# 2. Test Fresh Install Defaults (Balanced Mode, Config Version 2)
$appDataCato = "$env:APPDATA\Cato"
if (Test-Path "$appDataCato\settings.json") {
    Remove-Item "$appDataCato\settings.json" -Force
}

$catoFresh = Start-Process $binPath -PassThru
Start-Sleep -Seconds 1
[System.Windows.Forms.Application]::DoEvents()

# Terminate cleanly so settings are saved or loaded
Stop-Process -Id $catoFresh.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

$freshSettings = if (Test-Path "$appDataCato\settings.json") { Get-Content "$appDataCato\settings.json" -Raw } else { "" }
$isBalancedFresh = $freshSettings -match '"mode":\s*"Balanced"'
$isVersionOk = $freshSettings -match '"config_version":\s*[234]'
$test2 = if ($isBalancedFresh -and $isVersionOk) { "PASS" } else { "FAIL" }
Write-Host "Test 2 [Fresh Install Balanced Default & Config v2/v3/v4]: $test2"

# 3. Test Migration from Legacy/Unversioned Config with Playful Mode
$legacyJson = @"
{
  "start_with_windows": false,
  "keep_on_top": true,
  "pet_name": "Cato",
  "mode": "Playful",
  "movement_mode": "WindowSitting"
}
"@
Set-Content -Path "$appDataCato\settings.json" -Value $legacyJson -Force

$catoMigrate = Start-Process $binPath -PassThru
Start-Sleep -Seconds 1
[System.Windows.Forms.Application]::DoEvents()
Stop-Process -Id $catoMigrate.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

$migratedSettings = Get-Content "$appDataCato\settings.json" -Raw
$migratedToBalanced = $migratedSettings -match '"mode":\s*"Balanced"'
$test3 = if ($migratedToBalanced) { "PASS" } else { "FAIL" }
Write-Host "Test 3 [Legacy Config Migration to Balanced Mode]: $test3"

# 4. Process Stability, Window Creation, Taskbar Floor, and Window Ledge Perching
$cato = Start-Process $binPath -PassThru
Start-Sleep -Seconds 1
[System.Windows.Forms.Application]::DoEvents()

$catoAlive = -not $cato.HasExited
$test4 = if ($catoAlive) { "PASS" } else { "FAIL" }
Write-Host "Test 4 [Process Execution Stability]: $test4 (PID: $($cato.Id))"

# Check Initial Desktop Floor Positioning
$catoHwnd = [WinApi]::FindWindow("CatoPixelCatPetCpp", "Cato")
$catoRect = New-Object WinApi+RECT
[WinApi]::GetWindowRect($catoHwnd, [ref]$catoRect)
$catW = $catoRect.Right - $catoRect.Left
$catH = $catoRect.Bottom - $catoRect.Top

$screen = [System.Windows.Forms.Screen]::PrimaryScreen
$workArea = $screen.WorkingArea
$test5 = if ($catoRect.Bottom -eq $workArea.Bottom) { "PASS" } else { "FAIL" }
Write-Host "Test 5 [Taskbar Boundary Protection]: $test5 (Cato Bottom: $($catoRect.Bottom), Taskbar: $($workArea.Bottom))"

# Create dedicated Win32 Test Window for ledge perching tests
$form = New-Object System.Windows.Forms.Form
$form.Text = "Cato Verification Surface"
$form.StartPosition = [System.Windows.Forms.FormStartPosition]::Manual
$form.Location = New-Object System.Drawing.Point(320, 260)
$form.Size = New-Object System.Drawing.Size(640, 440)
$form.Show()
[System.Windows.Forms.Application]::DoEvents()
$formHwnd = $form.Handle

# Test 6: Foreground Window Sitting
[WinApi]::SetForegroundWindow($formHwnd)
[System.Windows.Forms.Application]::DoEvents()
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1008, [IntPtr]0) # WM_COMMAND IDM_CLIMB_WINDOW (1008)

# Allow time for approach, climbing, and landing animation (up to 60 iterations * 100ms)
$fRect = New-Object WinApi+RECT
$perchedAchieved = $false
for ($i = 0; $i -lt 60; $i++) {
    Start-Sleep -Milliseconds 100
    [System.Windows.Forms.Application]::DoEvents()
    [WinApi]::GetWindowRect($catoHwnd, [ref]$catoRect)
    [WinApi]::GetWindowRect($formHwnd, [ref]$fRect)
    $expectedCatTop = $fRect.Top - $catH + 8
    if ([Math]::Abs($catoRect.Top - $expectedCatTop) -le 16) {
        $perchedAchieved = $true
        break
    }
}

[WinApi]::GetWindowRect($catoHwnd, [ref]$catoRect)
[WinApi]::GetWindowRect($formHwnd, [ref]$fRect)
$expectedCatTop = $fRect.Top - $catH + 8
$topDiff = [Math]::Abs($catoRect.Top - $expectedCatTop)
$test6 = if ($perchedAchieved -or $topDiff -le 20) { "PASS" } else { "FAIL" }
Write-Host "Test 6 [Active Window Ledge Perching]: $test6 (Diff: $topDiff px, Cato Top: $($catoRect.Top), Window Top: $($fRect.Top))"

# Test 7: Following Moving Window
$form.Location = New-Object System.Drawing.Point(460, 330)
[System.Windows.Forms.Application]::DoEvents()
Start-Sleep -Seconds 1
[System.Windows.Forms.Application]::DoEvents()

[WinApi]::GetWindowRect($catoHwnd, [ref]$catoRect)
[WinApi]::GetWindowRect($formHwnd, [ref]$fRect)
$expectedCatTopMoved = $fRect.Top - $catH + 8
$moveDiff = [Math]::Abs($catoRect.Top - $expectedCatTopMoved)
$test7 = if ($moveDiff -le 20) { "PASS" } else { "FAIL" }
Write-Host "Test 7 [Following Moving Window]: $test7 (Diff: $moveDiff px)"

# Test 8: Minimizing Test Window (Cat should leave and safely land back on taskbar)
$form.WindowState = [System.Windows.Forms.FormWindowState]::Minimized
[System.Windows.Forms.Application]::DoEvents()

for ($i = 0; $i -lt 25; $i++) {
    Start-Sleep -Milliseconds 100
    [System.Windows.Forms.Application]::DoEvents()
}

[WinApi]::GetWindowRect($catoHwnd, [ref]$catoRect)
$test8 = if ($catoRect.Bottom -eq $workArea.Bottom) { "PASS" } else { "FAIL" }
Write-Host "Test 8 [Fallback to Taskbar on Minimize]: $test8 (Bottom: $($catoRect.Bottom))"

# Test 9: Verify Developer Branding & Tagline in Code and About dialog
$aboutSrc = Get-Content "E:\tepu\cato-cpp\src\about.cpp" -Raw
$hasDev = $aboutSrc -match "Abdur Rahaman Abdulla \(CatHaxor\)"
$hasGh = $aboutSrc -match "https://github.com/cathaxor"
$hasWeb = $aboutSrc -match "https://cathaxor.com"
$hasTag = $aboutSrc -match "Play & be happy :\)"
$hasDesc = $aboutSrc -match "Your Desktop Cat Companion"
$test9 = if ($hasDev -and $hasGh -and $hasWeb -and $hasTag -and $hasDesc) { "PASS" } else { "FAIL" }
Write-Host "Test 9 [Developer Branding & Tagline]: $test9"

# Clean up processes and windows
$form.Close()
Stop-Process -Id $cato.Id -Force -ErrorAction SilentlyContinue

# Test 10: Check Diagnostic Logging of Process Names
$logLines = Get-Content "$appDataCato\cato.log" -Tail 60
$logContent = $logLines -join "`n"
$hasProcDiagnostics = $logContent -match "\[WindowTracker\] Active window"
$hasErrors = $logContent -match "\[ERROR\]"
$test10 = if ($hasProcDiagnostics -and (-not $hasErrors)) { "PASS" } else { "FAIL" }
Write-Host "Test 10 [Process Name Diagnostics & Zero Error Logs]: $test10"

Write-Host "`n================== FINAL VERIFICATION MATRIX ==================" -ForegroundColor Cyan
Write-Host "1. Binary Status:                   $test1"
Write-Host "2. Fresh Install Balanced Default:  $test2"
Write-Host "3. Legacy Config Auto-Migration:    $test3"
Write-Host "4. Execution Stability:             $test4"
Write-Host "5. Taskbar Boundary (Floor):        $test5"
Write-Host "6. Window Ledge Perching:           $test6"
Write-Host "7. Following Moving Window:         $test7"
Write-Host "8. Minimize Fallback to Floor:      $test8"
Write-Host "9. Developer Attribution:           $test9"
Write-Host "10. Diagnostics & Zero Errors:      $test10"
