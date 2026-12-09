# Bring the PPSSPP window to the foreground (no clicks needed).
Add-Type @"
using System; using System.Runtime.InteropServices;
public class F { [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
[DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, UIntPtr e); }
"@
$h = (Get-Process PPSSPPWindows64 | Select-Object -First 1).MainWindowHandle
if ([F]::GetForegroundWindow() -eq $h) { return $true }
# ALT tap lets SetForegroundWindow through; only sent while another app is in front,
# so it never opens PPSSPP's own menu bar.
[F]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); [F]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
[F]::ShowWindow($h, 9) | Out-Null
[F]::SetForegroundWindow($h)
