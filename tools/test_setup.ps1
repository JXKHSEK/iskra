param(
    [string]$Root = (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;
public class Cap {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr hwnd, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint msg, IntPtr wp, string lp);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr wp, IntPtr lp);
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
  public static void Click(IntPtr h) {
    SendMessage(h, 0x201, (IntPtr)1, (IntPtr)((5 << 16) | 5));
    SendMessage(h, 0x202, IntPtr.Zero, (IntPtr)((5 << 16) | 5));
  }
}
"@ -ReferencedAssemblies System.Drawing

$stage = Join-Path $env:TEMP "iskra_setup_test"
$dest = Join-Path $env:TEMP "iskra_setup_dest"
$png = Join-Path $env:TEMP "iskra_setup_done.png"

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
New-Item -ItemType Directory -Force (Join-Path $stage "files\modules") | Out-Null
New-Item -ItemType Directory -Force (Join-Path $stage "files\examples") | Out-Null
Copy-Item (Join-Path $Root "IskraSetup.exe") (Join-Path $stage "IskraSetup.exe") -Force
Copy-Item (Join-Path $Root "iskra.exe") (Join-Path $stage "files\iskra.exe") -Force
Copy-Item (Join-Path $Root "iskra_ide.exe") (Join-Path $stage "files\iskra_ide.exe") -Force
Set-Content (Join-Path $stage "files\modules\json.isk") -Value '# test module' -Encoding utf8
Set-Content (Join-Path $stage "files\examples\hello.isk") -Value 'print("hello from Iskra")' -Encoding utf8

$p = Start-Process -FilePath (Join-Path $stage "IskraSetup.exe") -PassThru
Start-Sleep -Milliseconds 1000
$p.Refresh()
$hwnd = $p.MainWindowHandle
if ($hwnd -eq [IntPtr]::Zero) { throw "installer window not found" }

$edit = [Cap]::GetDlgItem($hwnd, 108)
$chk1 = [Cap]::GetDlgItem($hwnd, 106)
$chk2 = [Cap]::GetDlgItem($hwnd, 107)
$install = [Cap]::GetDlgItem($hwnd, 104)
[Cap]::SendMessageW($edit, 0x000C, [IntPtr]::Zero, $dest) | Out-Null
[Cap]::Click($chk1)
[Cap]::Click($chk2)
Start-Sleep -Milliseconds 200
[Cap]::Click($install)
Start-Sleep -Milliseconds 600

$bmp = [Cap]::Grab($hwnd)
$bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
Write-Host "screenshot: $png"

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue

$expected = @(
    "iskra.exe",
    "iskra_ide.exe",
    "modules\json.isk",
    "examples\hello.isk"
)
$ok = $true
foreach ($rel in $expected) {
    if (-not (Test-Path (Join-Path $dest $rel))) {
        Write-Host "MISSING: $rel"
        $ok = $false
    }
}
Write-Host ("install test: {0}" -f ($(if ($ok) { "PASS" } else { "FAIL" })))
