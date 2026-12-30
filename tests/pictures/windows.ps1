# SPDX-License-Identifier: GPL-3.0-only
# windows.ps1 FILE: a picture of the window of the gallery, for take.sh.
param([string]$file)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class Win {
  public struct Rect { public int Left, Top, Right, Bottom; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr w, out Rect r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr w, IntPtr dc, uint flags);
}
"@
[void][Win]::SetProcessDPIAware()
$window = (Get-Process gallery).MainWindowHandle
$r = New-Object Win+Rect
[void][Win]::GetClientRect($window, [ref]$r)
$bitmap = New-Object System.Drawing.Bitmap ($r.Right, $r.Bottom)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$dc = $graphics.GetHdc()
# 3: without the frame, and also what the GPU drew
$ok = [Win]::PrintWindow($window, $dc, 3)
$graphics.ReleaseHdc($dc)
if (-not $ok) { throw "no picture" }
$bitmap.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
