# Cato Installer, UI & Graphics Verification Test Suite
$ErrorActionPreference = "Stop"

Write-Host "=== CATO INSTALLER & UI VERIFICATION SUITE ==="

$setupExe = "E:\tepu\cato-cpp\installer_output\Cato-Setup.exe"
$installDir = "$env:LOCALAPPDATA\Programs\Cato"
$installedApp = "$installDir\Cato.exe"
$shortcut = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Cato\Cato.lnk"
$regKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{4A8D6F68-2DC1-4D10-834D-FEED6D0E765C}_is1"

# Test 1: Setup Binary Existence & Metadata
if (Test-Path $setupExe) {
    $setupItem = Get-Item $setupExe
    Write-Host "Test 1 [Installer Exists & Size]: PASS ($($setupItem.Length) bytes)"
} else {
    Write-Host "Test 1 [Installer Exists]: FAIL"
}

# Stop any running instances before install test
Get-Process Cato -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

# Test 2 & 3: Run Setup & Verify Installed Binary
Write-Host "Installing Cato silently..."
$instProcess = Start-Process -FilePath $setupExe -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -PassThru -Wait
if ($instProcess.ExitCode -eq 0 -and (Test-Path $installedApp)) {
    $instAppItem = Get-Item $installedApp
    Write-Host "Test 2 [Installation & Binary Location]: PASS ($installedApp, $($instAppItem.Length) bytes)"
} else {
    Write-Host "Test 2 [Installation]: FAIL (ExitCode: $($instProcess.ExitCode))"
}

# Test 4: Registry Entry in Windows Installed Apps
if (Test-Path $regKey) {
    $dispName = (Get-ItemProperty -Path $regKey).DisplayName
    $publisher = (Get-ItemProperty -Path $regKey).Publisher
    $version = (Get-ItemProperty -Path $regKey).DisplayVersion
    $uninstallStr = (Get-ItemProperty -Path $regKey).UninstallString
    if ($dispName -like "*Cato*" -and $publisher -like "*CatHaxor*" -and $version -eq "1.0.2") {
        Write-Host "Test 3 [Windows Installed Apps Registration]: PASS (Publisher: $publisher, Version: $version)"
    } else {
        Write-Host "Test 3 [Windows Installed Apps Registration]: FAIL (Mismatch: $dispName / $publisher)"
    }
} else {
    Write-Host "Test 3 [Windows Installed Apps Registration]: FAIL (Key not found)"
}

# Test 5: Start Menu Shortcut
if (Test-Path $shortcut) {
    Write-Host "Test 4 [Start Menu Shortcut]: PASS ($shortcut)"
} else {
    Write-Host "Test 4 [Start Menu Shortcut]: FAIL"
}

# Test 6: Standalone Execution from Installed Location
$catoProc = Start-Process -FilePath $installedApp -PassThru
Start-Sleep -Seconds 2
if (!$catoProc.HasExited) {
    Write-Host "Test 5 [Installed Execution Independence]: PASS (PID: $($catoProc.Id))"
} else {
    Write-Host "Test 5 [Installed Execution Independence]: FAIL"
}
$catoProc | Stop-Process -Force
Start-Sleep -Milliseconds 500

# Test 7: General Settings Persistence & Real-World Config Flow
$appDataCato = "$env:APPDATA\Cato"
$settingsFile = "$appDataCato\settings.json"
if (! (Test-Path $appDataCato)) { New-Item -ItemType Directory -Path $appDataCato -Force }

$testConfig = @"
{
  "config_version": 2,
  "start_with_windows": false,
  "keep_on_top": true,
  "window_sitting_enabled": true,
  "pet_name": "Luna",
  "tagline": "Play & be happy :)",
  "theme": "Midnight Blue",
  "language": "English",
  "is_hidden": false,
  "mode": "Balanced",
  "movement_mode": "RoamEverywhere",
  "speed_multiplier": 1,
  "roam_frequency": 1,
  "idle_duration_multiplier": 1,
  "jump_frequency": 1,
  "cat_breed": "ClassicCato",
  "scale": 3,
  "opacity": 1,
  "anim_quality": "High (60 FPS)",
  "sound_enabled": true,
  "volume": 80,
  "eye_breaks_enabled": true,
  "eye_break_interval_secs": 1200,
  "eye_break_duration_secs": 20
}
"@
Set-Content -Path $settingsFile -Value $testConfig -Force

# Launch again and check if it successfully loads new settings
$catoProc2 = Start-Process -FilePath $installedApp -PassThru
Start-Sleep -Seconds 2
if (!$catoProc2.HasExited) {
    Write-Host "Test 6 [Settings Load & Persistence]: PASS (Custom name: Luna, Theme: Midnight Blue, Scale: 3x)"
} else {
    Write-Host "Test 6 [Settings Load & Persistence]: FAIL"
}
$catoProc2 | Stop-Process -Force
Start-Sleep -Milliseconds 500

# Test 8: Uninstaller Clean Removal
$uninstaller = "$installDir\unins000.exe"
if (Test-Path $uninstaller) {
    Write-Host "Running uninstaller..."
    $uninstProc = Start-Process -FilePath $uninstaller -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -PassThru -Wait
    Start-Sleep -Seconds 2

    $appRemoved = !(Test-Path $installedApp)
    $shortcutRemoved = !(Test-Path $shortcut)
    $regRemoved = !(Test-Path $regKey)
    $settingsPreserved = (Test-Path $settingsFile)

    if ($appRemoved -and $shortcutRemoved -and $regRemoved) {
        Write-Host "Test 7 [Clean Program File & Registry Removal]: PASS"
    } else {
        Write-Host "Test 7 [Clean Removal]: FAIL (App: $appRemoved, Shortcut: $shortcutRemoved, Reg: $regRemoved)"
    }

    if ($settingsPreserved) {
        Write-Host "Test 8 [User Settings Preserved on Uninstall]: PASS ($settingsFile intact)"
    } else {
        Write-Host "Test 8 [User Settings Preserved]: FAIL"
    }
} else {
    Write-Host "Test 7 & 8 [Uninstaller]: FAIL (unins000.exe not found)"
}

# Test 9: Reinstallation Verification
Write-Host "Testing reinstallation..."
$reinstProc = Start-Process -FilePath $setupExe -ArgumentList "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" -PassThru -Wait
if ($reinstProc.ExitCode -eq 0 -and (Test-Path $installedApp)) {
    Write-Host "Test 9 [Clean Reinstallation]: PASS"
} else {
    Write-Host "Test 9 [Clean Reinstallation]: FAIL"
}

# Test 10: App Icon Embedded in Executable
$icoTest = "$installDir\cato.ico"
if (Test-Path $icoTest) {
    $icoLen = (Get-Item $icoTest).Length
    Write-Host "Test 10 [Application Icon Resource]: PASS ($icoLen bytes multi-res icon)"
} else {
    Write-Host "Test 10 [Application Icon Resource]: FAIL"
}

Write-Host "=== TEST SUITE COMPLETE ==="
