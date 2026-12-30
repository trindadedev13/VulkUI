# SPDX-License-Identifier: GPL-3.0-only
# windows.ps1 FILE: a picture of the whole screen, for take.sh.
param([string]$file)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bitmap = New-Object System.Drawing.Bitmap ($screen.Width, $screen.Height)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.CopyFromScreen(0, 0, 0, 0, $bitmap.Size)
$bitmap.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
