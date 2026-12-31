# The installer in both its jobs: a new PC, and changing an installation. Needs a
# throwaway Windows machine (GitHub Actions): DO NOT run it on a PC you use.
param([string]$Setup = 'build\AchmaTaskbar-Setup.exe')
if (-not $env:GITHUB_ACTIONS) { throw 'This test is only for a throwaway CI machine.' }
$ErrorActionPreference = 'Stop'
$script:bad = 0
$dir = "${env:ProgramFiles(x86)}\Achma Taskbar"
$menu = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Achma Taskbar"
$hosts = "$env:windir\System32\drivers\etc\hosts"
$nb = "$env:LOCALAPPDATA\Programs\NohBoard\NohBoard.exe"
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$unKey = 'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\AchmaTaskbar'
$all = [ordered]@{ prayer='AchmaPrayerTray'; 'ai-hub'='AchmaAIHubTray'; 'google-hub'='AchmaGoogleHubTray'; keyboard='AchmaKeyboardTray'; jail='AchmaJailTray'; cage='AchmaCageTray' }
function Check($name, $ok) { if ($ok) { "ok    $name" } else { "FAIL  $name"; $script:bad++ } }
function RunSetup($exe, $arg) { (Start-Process $exe $arg -Wait -PassThru).ExitCode }
function WaitFor($sec, [scriptblock]$t) { $e = (Get-Date).AddSeconds($sec); while ((Get-Date) -lt $e) { if (& $t) { return $true }; Start-Sleep -Milliseconds 300 }; $false }
function Service { [bool](Get-Service AchmaGuard -ErrorAction SilentlyContinue) }
# exactly these icons: program, login entry and Start menu, and nothing of the others
function Only($names) {
    $run = Get-ItemProperty $runKey
    foreach ($k in $all.Keys) {
        $want = $k -in $names
        if ((Test-Path "$dir\$k-tray.exe") -ne $want) { Write-Host "      $k program"; return $false }
        if ([bool]$run.($all[$k]) -ne $want) { Write-Host "      $k login entry"; return $false }
    }
    $links = @(Get-ChildItem $menu -Filter *.lnk).Count
    if ($links -ne $names.Count + 1) { Write-Host "      $links links"; return $false }
    $true
}
$h0 = (Get-FileHash $hosts).Hash

'--- new PC'
Check 'exit code' ((RunSetup $Setup '/S /ICONS=prayer,keyboard') -eq 0)
Check 'only the chosen icons' (Only 'prayer','keyboard')
Check 'no service when nothing needs it' (-not (Service))
Check 'NohBoard installed for this user' (Test-Path $nb)
Check 'NohBoard has its keyboards' (Test-Path "$env:LOCALAPPDATA\Programs\NohBoard\keyboards")
Check 'the installer is kept for later' ((Get-FileHash "$dir\AchmaTaskbar-Setup.exe").Hash -eq (Get-FileHash $Setup).Hash)
Check 'Modify button in Windows Settings' ((Get-ItemProperty $unKey).ModifyPath -like '*AchmaTaskbar-Setup.exe*' -and $null -eq (Get-ItemProperty $unKey).NoModify)

'--- keyboard icon'
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c,string t); [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l); [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h,int i);'
$tray = Start-Process "$dir\keyboard-tray.exe" -PassThru
Check 'runs' (WaitFor 10 { [W.U]::FindWindow('AchmaKeyboardTray.Main', [NullString]::Value) -ne 0 })
$w = [W.U]::FindWindow('AchmaKeyboardTray.Main', [NullString]::Value)
function Click { $null = [W.U]::PostMessage($w, 0x8001, [IntPtr]1, [IntPtr]0x202) }
Click
Check 'click opens NohBoard' (WaitFor 40 { (Get-Process NohBoard -ErrorAction SilentlyContinue).MainWindowHandle -gt 0 })
function Top { ([W.U]::GetWindowLong((Get-Process NohBoard).MainWindowHandle, -20) -band 8) -ne 0 }
function Menu($id) { $null = [W.U]::PostMessage($w, 0x111, [IntPtr]$id, [IntPtr]0) }
function SavedTop { (Get-Content "$env:APPDATA\NohBoard\NohBoard.json" -Raw | ConvertFrom-Json).AlwaysOnTop }
Start-Sleep 2
Check 'not on top at first' (-not (Top))
Menu 2
Check 'always on top, at once' (WaitFor 5 { Top })
Click
Check 'click again closes it' (WaitFor 15 { -not (Get-Process NohBoard -ErrorAction SilentlyContinue) })
Check 'always on top is saved for NohBoard' (WaitFor 8 { SavedTop })
Check 'and its other settings are still there' ((Get-Content "$env:APPDATA\NohBoard\NohBoard.json" -Raw | ConvertFrom-Json).LoadedKeyboard)
Start-Sleep 1; Click
Check 'opens on top next time' (WaitFor 40 { (Get-Process NohBoard -ErrorAction SilentlyContinue).MainWindowHandle -gt 0 -and (Top) })
Start-Sleep 2; Click; $null = WaitFor 15 { -not (Get-Process NohBoard -ErrorAction SilentlyContinue) }
Menu 2
Check 'can be switched off while closed' (WaitFor 8 { -not (SavedTop) })

$nbKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{8E9B7D4A-3B42-4F55-9A1C-4A2F0E8B6C91}_is1'
$latest = (Invoke-RestMethod 'https://api.github.com/repos/achma-learning/NohBoard-by-achma/releases/latest' -Headers @{ Authorization = "Bearer $env:GH_TOKEN" }).tag_name.TrimStart('v')
Check "the packed NohBoard is the latest release ($latest)" ((Get-ItemProperty $nbKey).DisplayVersion -eq $latest)
# pretend it is old, and spoil the program: the icon must notice and really replace it
$good = (Get-FileHash $nb).Hash
Set-ItemProperty $nbKey DisplayVersion '0.9.0'; Add-Content $nb 'old'
Stop-Process $tray; $tray.WaitForExit()
$tray = Start-Process "$dir\keyboard-tray.exe" -PassThru
Check 'an old NohBoard is updated by itself' (WaitFor 150 { (Get-ItemProperty $nbKey).DisplayVersion -eq $latest })
Check 'with the real program' (WaitFor 20 { try { (Get-FileHash $nb).Hash -eq $good } catch { $false } })
Check 'and the download is cleaned up' (WaitFor 20 { -not (Test-Path "$env:APPDATA\AchmaTray\NohBoard-Setup.exe") })

'--- changing it, with the kept copy'
$own = "$dir\AchmaTaskbar-Setup.exe"
Check 'exit code' ((RunSetup $own '/S /ICONS=ai,jail') -eq 0)
Check 'added and removed' (Only 'ai-hub','jail')
Check 'a removed icon is closed' ($tray.HasExited)
Check 'service added for Laptop Jail' ((Get-Service AchmaGuard).Status -eq 'Running')
Check 'NohBoard itself stays' (Test-Path $nb)

'--- update keeps the choices'
Remove-ItemProperty $runKey AchmaAIHubTray
Check 'exit code' ((RunSetup $Setup '/S') -eq 0)
Check 'same icons' ((Test-Path "$dir\ai-hub-tray.exe") -and (Test-Path "$dir\jail-tray.exe") -and -not (Test-Path "$dir\prayer-tray.exe") -and -not (Test-Path "$dir\keyboard-tray.exe"))
Check 'an icon told not to start with Windows still does not' (-not (Get-ItemProperty $runKey).AchmaAIHubTray)

'--- Laptop Jail cannot be removed while locked'
$null = & "$dir\achma-guard.exe" --send 'JAIL 1 example.org'
Check 'refused' ((RunSetup $own '/S /ICONS=ai') -eq 5)
Check 'still there and locked' ((Test-Path "$dir\jail-tray.exe") -and (Get-Content $hosts -Raw) -match 'example\.org')
Check 'lock ends' (WaitFor 80 { (& "$dir\achma-guard.exe" --send STATUS) -match ' jail=0 ' })
Check 'then it can' ((RunSetup $own '/S /ICONS=ai') -eq 0)
Check 'jail and service gone, hosts untouched' (-not (Service) -and -not (Test-Path "$dir\achma-guard.exe") -and (Get-FileHash $hosts).Hash -eq $h0)

'--- uninstall'
Check 'exit code' ((RunSetup "$dir\uninstall.exe" "/S _?=$dir") -eq 0)
Check 'folder empty' (-not (Get-ChildItem $dir -ErrorAction SilentlyContinue | Where-Object Name -ne 'uninstall.exe'))
Check 'menu gone' (-not (Test-Path $menu))
Check 'NohBoard stays' (Test-Path $nb)
if ($script:bad) { "$script:bad FAILED"; exit 1 } else { 'all passed' }
