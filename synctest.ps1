# SyncLight test for Windows: right = blue, top = green, left = red
# Change these to the number of LEDs on each side
$RIGHT = 15
$TOP   = 30
$LEFT  = 15

Add-Type -Namespace Sync -Name Hid -MemberDefinition @'
[DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)]
public static extern Microsoft.Win32.SafeHandles.SafeFileHandle CreateFile(
    string name, uint access, uint share, IntPtr sec, uint mode, uint flags, IntPtr template);
[DllImport("kernel32.dll", SetLastError=true)]
public static extern bool WriteFile(Microsoft.Win32.SafeHandles.SafeFileHandle h,
    byte[] data, int count, out int written, IntPtr overlapped);
'@

$dev = Get-PnpDevice -PresentOnly |
    Where-Object InstanceId -like "HID\VID_1A86&PID_FE07&MI_00*" |
    Select-Object -First 1
if (-not $dev) { Write-Host "Strip not found"; return }

$path = "\\?\" + $dev.InstanceId.Replace("\", "#") + "#{4d1e55b2-f16f-11cf-88cb-001111000030}"
$h = [Sync.Hid]::CreateFile($path, [uint32]3221225472, 3, [IntPtr]::Zero, 3, 0, [IntPtr]::Zero)
if ($h.IsInvalid) { Write-Host "Could not open the strip. Close SyncLight and try again."; return }

# Frame: S C length(2) id 0x80 segments checksum
$t = 1 + $RIGHT
$l = $t + $TOP
$frame = @(0x53, 0x43, 0, 22, 1, 0x80,
    1,  0, 0, 80, $RIGHT,
    $t, 0, 80, 0, ($l - 1),
    $l, 80, 0, 0, ($l + $LEFT - 1))
$sum = ($frame | Measure-Object -Sum).Sum -band 0xFF
$frame += $sum

# 65 bytes: report ID 0 followed by 64 bytes of data
$report = New-Object byte[] 65
for ($i = 0; $i -lt $frame.Count; $i++) { $report[$i + 1] = $frame[$i] }

$written = 0
$ok = [Sync.Hid]::WriteFile($h, $report, 65, [ref]$written, [IntPtr]::Zero)
Write-Host "Sent: $ok ($written bytes)"
$h.Close()
