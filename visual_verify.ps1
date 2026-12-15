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
Write-Host "==================== CATO VISUAL VERIFICATION & AUDIT ====================" -ForegroundColor Cyan

# 1. Verify Cato.exe Executable
$binPath = "E:\tepu\cato-cpp\build\bin\Cato.exe"
$binItem = Get-Item $binPath
$catoHash = (Get-FileHash $binPath -Algorithm SHA256).Hash
Write-Host "Cato Executable: $($binItem.Length) bytes, $($binItem.LastWriteTime)"
Write-Host "Cato SHA256: $catoHash"
Write-Host "Cato Binary Ready: PASS"

# Create screenshots output directory
$shotsDir = "E:\tepu\cato-cpp\verification_screenshots"
if (-not (Test-Path $shotsDir)) { New-Item -ItemType Directory -Path $shotsDir -Force }

# Function to capture Cato window to file
function Capture-CatoWindow($catoHwnd, $filePath) {
    $r = New-Object WinApi+RECT
    [WinApi]::GetWindowRect($catoHwnd, [ref]$r)
    $w = [Math]::Max(1, $r.Right - $r.Left)
    $h = [Math]::Max(1, $r.Bottom - $r.Top)
    
    $bmp = New-Object System.Drawing.Bitmap($w, $h)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $h)), [System.Drawing.CopyPixelOperation]::SourceCopy)
    $bmp.Save($filePath, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bmp.Dispose()
    Write-Host "Captured screenshot: $filePath ($w x $h at [$($r.Left), $($r.Top)])"
}

# 3. Start Cato in Balanced Mode
$catoProc = Start-Process $binPath -PassThru
Start-Sleep -Seconds 1
[System.Windows.Forms.Application]::DoEvents()

$catoHwnd = [WinApi]::FindWindow("CatoPixelCatPetCpp", "Cato")
Write-Host "Cato Main Window HWND: 0x$([Convert]::ToString($catoHwnd.ToInt64(), 16))"

# Capture 1: Idle
Start-Sleep -Milliseconds 500
Capture-CatoWindow $catoHwnd "$shotsDir\01_running_idle.png"

# Capture 2: Walk Right
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1012, [IntPtr]0) # IDM_WALK_RIGHT
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\02_running_walk.png"

# Capture 3: Run
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1010, [IntPtr]0) # IDM_RUN
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\03_running_run.png"

# Capture 4: Jump
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1009, [IntPtr]0) # IDM_JUMP
Start-Sleep -Milliseconds 250
Capture-CatoWindow $catoHwnd "$shotsDir\04_running_jump.png"
Start-Sleep -Milliseconds 600

# Capture 5: Sleep
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1002, [IntPtr]0) # IDM_MODE_SLEEPING
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\05_running_sleep.png"

# Capture 6: Scratch
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1013, [IntPtr]0) # IDM_SCRATCH
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\06_running_scratch.png"

# Capture 7: Groom
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1014, [IntPtr]0) # IDM_GROOM
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\07_running_groom.png"

# Capture 8: Play
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1020, [IntPtr]0) # IDM_PLAY
Start-Sleep -Milliseconds 400
Capture-CatoWindow $catoHwnd "$shotsDir\08_running_play.png"

# Return to Balanced mode
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1003, [IntPtr]0) # IDM_MODE_BALANCED

# Test Window Sitting
$form = New-Object System.Windows.Forms.Form
$form.Text = "Cato Target Window"
$form.StartPosition = [System.Windows.Forms.FormStartPosition]::Manual
$form.Location = New-Object System.Drawing.Point(350, 280)
$form.Size = New-Object System.Drawing.Size(600, 400)
$form.Show()
[System.Windows.Forms.Application]::DoEvents()
$formHwnd = $form.Handle

[WinApi]::SetForegroundWindow($formHwnd)
[System.Windows.Forms.Application]::DoEvents()
[WinApi]::SendMessage($catoHwnd, 0x0111, [IntPtr]1008, [IntPtr]0) # IDM_CLIMB_WINDOW

for ($i = 0; $i -lt 25; $i++) {
    Start-Sleep -Milliseconds 100
    [System.Windows.Forms.Application]::DoEvents()
}

# Capture 9: Window Perched
Capture-CatoWindow $catoHwnd "$shotsDir\09_running_window_perched.png"

# Measure perching accuracy
$cRect = New-Object WinApi+RECT
[WinApi]::GetWindowRect($catoHwnd, [ref]$cRect)
$fRect = New-Object WinApi+RECT
[WinApi]::GetWindowRect($formHwnd, [ref]$fRect)
$catH = $cRect.Bottom - $cRect.Top
$expectedTop = $fRect.Top - $catH + 8
$perchDiff = [Math]::Abs($cRect.Top - $expectedTop)
$testPerch = if ($perchDiff -le 15) { "PASS" } else { "FAIL" }
Write-Host "Window Ledge Perch Test: $testPerch (Diff: $perchDiff px)"

# Close test window and allow cat to return to taskbar
$form.Close()
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep -Milliseconds 100
    [System.Windows.Forms.Application]::DoEvents()
}

[WinApi]::GetWindowRect($catoHwnd, [ref]$cRect)
$workArea = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$floorDiff = [Math]::Abs($cRect.Bottom - $workArea.Bottom)
$testFloor = if ($floorDiff -eq 0) { "PASS" } else { "FAIL" }
Write-Host "Taskbar Floor Docking: $testFloor (Bottom: $($cRect.Bottom), Taskbar: $($workArea.Bottom))"

# Stop Cato process
Stop-Process -Id $catoProc.Id -Force -ErrorAction SilentlyContinue

# Verify Tepu.exe SHA256 again
$finalHash = (Get-FileHash $tepuPath -Algorithm SHA256).Hash
$finalIntact = ($finalHash -eq $expectedHash)
Write-Host "Final Reference Integrity: $(if ($finalIntact) { 'PASS' } else { 'FAIL' })"

# Check log for errors
$logPath = "$env:APPDATA\Cato\cato.log"
$logLines = Get-Content $logPath -Tail 30
$hasErr = ($logLines -match "\[ERROR\]").Count -gt 0
$testLog = if (-not $hasErr) { "PASS" } else { "FAIL" }
Write-Host "Log Zero Error Status: $testLog"

Write-Host "`nAll verification steps completed."
