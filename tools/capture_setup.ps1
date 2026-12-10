Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;
public class Cap {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
  public struct RECT { public int Left, Top, Right, Bottom; }
  public static Bitmap Grab(IntPtr h) {
    RECT r; GetWindowRect(h, out r);
    var bmp = new Bitmap(r.Right-r.Left, r.Bottom-r.Top);
    using (var g = Graphics.FromImage(bmp)) {
      IntPtr hdc = g.GetHdc();
      PrintWindow(h, hdc, 2);
      g.ReleaseHdc(hdc);
    }
    return bmp;
  }
}
"@ -ReferencedAssemblies System.Drawing

$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$p = Start-Process -FilePath (Join-Path $root "IskraSetup.exe") -PassThru
Start-Sleep -Milliseconds 1200
$p.Refresh()
Write-Host "hwnd=$($p.MainWindowHandle) title=$($p.MainWindowTitle)"
if ($p.MainWindowHandle -ne 0) {
  [Cap]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
  Start-Sleep -Milliseconds 300
  $bmp = [Cap]::Grab($p.MainWindowHandle)
  $out = Join-Path $env:TEMP "iskra_setup_ui.png"
  $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Host "saved $out $($bmp.Width)x$($bmp.Height)"
}
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
